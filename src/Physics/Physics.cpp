#include "Shapes.hpp"
#include <algorithm>
#include <cmath>
#include <cfloat>
namespace Dov::Physics {
static void direction(std::vector<Vec3> &axes, Vec3 v) {
    float length = glm::length(v);
    if (length == 0)
        return;
    v /= length;
    for (auto a : axes)
        if (std::abs(glm::dot(a, v)) > .999999f)
            return;
    axes.push_back(v);
}
void append(std::vector<Solid> &out, const Mat4 &world, const Collision &c) {
    for (auto &box : c.boxes)
        for (auto &part : box.parts) {
            const auto &mesh = hull(part.shape);
            auto transform = world * box.pose.matrix() * part.basis;
            auto &solid = out.emplace_back();
            solid.friction = c.friction;
            auto &p = solid.points;
            p.reserve(mesh.points.size());
            for (auto v : mesh.points) {
                p.emplace_back(transform * glm::vec4(v, 1));
                solid.box.min = glm::min(solid.box.min, p.back());
                solid.box.max = glm::max(solid.box.max, p.back());
            }
            for (auto &face : mesh.faces) {
                direction(solid.normals, glm::cross(p[face[1]] - p[face[0]], p[face[2]] - p[face[0]]));
                auto last = face.back();
                for (auto i : face) {
                    direction(solid.edges, p[i] - p[last]);
                    last = i;
                }
            }
        }
}
Aabb bounds(const Scene &scene, const Id &id) {
    std::vector<Solid> parts;
    if (scene.collisions.contains(id))
        append(parts, scene.world(id), scene.collisions.at(id));
    else
        append(parts, scene.world(id), Collision{});
    auto result = parts.front().box;
    for (auto &s : parts) {
        result.min = glm::min(result.min, s.box.min);
        result.max = glm::max(result.max, s.box.max);
    }
    return result;
}
std::pair<float, float> project(const Solid &s, Vec3 n) {
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (auto p : s.points) {
        float x = glm::dot(p, n);
        lo = std::min(lo, x);
        hi = std::max(hi, x);
    }
    return {lo, hi};
}
// Sweep convex parts by intersecting the travel intervals on all separating axes.
static float limit(const Solid &a, const Solid &b, int axis, float step) {
    Aabb range = a.box;
    range.min[axis] += std::min(0.f, step);
    range.max[axis] += std::max(0.f, step);
    if (!overlaps(range, b.box))
        return step;
    float enter = -FLT_MAX, leave = FLT_MAX;
    auto test = [&](Vec3 n) {
        float len = glm::length(n);
        if (len < 1e-6f)
            return true;
        n /= len;
        auto [lo, hi] = project(a, n);
        auto [left, right] = project(b, n);
        float speed = n[axis] * step;
        if (std::abs(speed) < 1e-8f)
            return hi > left + 1e-6f && right > lo + 1e-6f;
        float start = (left - hi) / speed, end = (right - lo) / speed;
        if (start > end)
            std::swap(start, end);
        enter = std::max(enter, start);
        leave = std::min(leave, end);
        return enter < leave && leave > 0 && enter < 1;
    };
    for (auto n : a.normals)
        if (!test(n))
            return step;
    for (auto n : b.normals)
        if (!test(n))
            return step;
    for (auto u : a.edges)
        for (auto v : b.edges)
            if (!test(glm::cross(u, v)))
                return step;
    if (enter < 0) {
        float centers = (b.box.min[axis] + b.box.max[axis]) - (a.box.min[axis] + a.box.max[axis]);
        return centers * step > 0 ? 0.f : step;
    }
    return enter * step;
}
static bool intersectsAxis(const Aabb &a, const Aabb &b, int axis) {
    return a.min[axis] < b.max[axis] && a.max[axis] > b.min[axis];
}
bool overlaps(const Aabb &a, const Aabb &b) {
    return intersectsAxis(a, b, 0) && intersectsAxis(a, b, 1) && intersectsAxis(a, b, 2);
}
bool ancestor(const Scene &s, const Id &a, const Id &b) {
    for (Id p = s.at(b).parent; !p.empty(); p = s.at(p).parent)
        if (p == a)
            return true;
    return false;
}
static void sweep(Scene &s, const Id &id, Vec3 target, Vec3 *velocity) {
    auto &object = s.at(id);
    const Vec3 original = object.transform.position;
    if (!s.collisions.contains(id) || !s.collisions.at(id).enabled || s.collisions.at(id).trigger || !s.enabled(id)) {
        object.transform.position = target;
        return;
    }
    const Mat4 parent = object.parent.empty() ? Mat4(1) : s.world(object.parent);
    const auto basis = glm::mat3(parent);
    const float det = glm::determinant(basis);
    if (!std::isfinite(det) || det == 0.f)
        return;
    const Vec3 desired = basis * (target - original);
    Vec3 applied(0);
    std::vector<Solid> moving, obstacles;
    append(moving, s.world(id), s.collisions.at(id));
    for (const auto &[other, collision] : s.collisions) {
        if (other == id || !collision.enabled || collision.trigger || !eligible(s.collisions.at(id), collision) || !s.contains(other) || !s.enabled(other) ||
            ancestor(s, id, other) || ancestor(s, other, id))
            continue;
        append(obstacles, s.world(other), collision);
    }
    for (int axis = 0; axis < 3; ++axis) {
        float step = desired[axis];
        if (step == 0)
            continue;
        float friction = 0;
        for (auto &part : moving)
            for (auto &wall : obstacles) {
                float shorter = limit(part, wall, axis, step);
                if (shorter != step) {
                    step = shorter;
                    friction = std::max(part.friction, wall.friction);
                }
            }
        for (auto &part : moving) {
            part.box.min[axis] += step;
            part.box.max[axis] += step;
            for (auto &p : part.points)
                p[axis] += step;
        }
        if (velocity && step != desired[axis]) {
            float reduction = friction * std::abs((*velocity)[axis]);
            (*velocity)[axis] = 0;
            float speed = glm::length(*velocity);
            if (speed > 0 && reduction > 0)
                *velocity *= std::max(0.f, 1.f - reduction / speed);
        }
        applied[axis] = step;
    }
    object.transform.position = applied == desired ? target : original + glm::inverse(basis) * applied;
}
void setPosition(Scene &s, const Id &id, Vec3 target) {
    if (auto b = s.bodies.find(id); b != s.bodies.end() && b->second.mode == BodyMode::Character) {
        moveCharacter(s, id, target);
        return;
    }
    sweep(s, id, target, nullptr);
}
void stepLegacy(Scene &s) {
    constexpr float dt = float(fixedStep);
    for (auto &[id, m] : s.motion) {
        if (!s.enabled(id) || s.bodies.contains(id))
            continue;
        auto &object = s.at(id);
        const Vec3 acceleration = s.appliedForce(id, m.force) / m.mass + m.acceleration + (m.useGravity ? s.gravity : Vec3(0));
        // Exact displacement for constant acceleration over one tick.
        Vec3 delta = dt * (m.velocity + m.impulse / m.mass + .5f * dt * acceleration);
        if (!object.parent.empty()) {
            auto basis = glm::mat3(s.world(object.parent));
            auto det = glm::determinant(basis);
            if (!std::isfinite(det) || det == 0.f)
                continue;
            delta = glm::inverse(basis) * delta;
        }
        m.velocity += m.impulse / m.mass + dt * acceleration;
        m.impulse = Vec3(0);
        sweep(s, id, object.transform.position + delta, &m.velocity);
    }
}
} // namespace Dov::Physics
