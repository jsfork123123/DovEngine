#include <DovEngine/Physics.hpp>
#include <algorithm>
#include <cmath>
namespace Dov::Physics {
Aabb bounds(const Scene &scene, const Id &id) {
    const auto world = scene.world(id);
    const Vec3 center(world[3]);
    const Vec3 extent = .5f * (glm::abs(Vec3(world[0])) +
                               glm::abs(Vec3(world[1])) +
                               glm::abs(Vec3(world[2])));
    return {center - extent, center + extent};
}
static bool intersectsAxis(const Aabb &a, const Aabb &b, int axis) {
    return a.min[axis] < b.max[axis] && a.max[axis] > b.min[axis];
}
bool overlaps(const Aabb &a, const Aabb &b) {
    return intersectsAxis(a, b, 0) && intersectsAxis(a, b, 1) && intersectsAxis(a, b, 2);
}
static bool ancestor(const Scene &s, const Id &a, const Id &b) {
    for (Id p = s.at(b).parent; !p.empty(); p = s.at(p).parent)
        if (p == a)
            return true;
    return false;
}
static void sweep(Scene &s, const Id &id, Vec3 target, Vec3 *velocity) {
    auto &object = s.at(id);
    const Vec3 original = object.transform.position;
    if (!s.collisions.contains(id) || !s.collisions.at(id).enabled || !s.enabled(id)) {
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
    auto moving = bounds(s, id);
    std::vector<Aabb> obstacles;
    for (const auto &[other, collision] : s.collisions) {
        if (other == id || !collision.enabled || !s.contains(other) || !s.enabled(other) ||
            ancestor(s, id, other) || ancestor(s, other, id))
            continue;
        obstacles.push_back(bounds(s, other));
    }
    for (int axis = 0; axis < 3; ++axis) {
        float step = desired[axis];
        if (step == 0)
            continue;
        const int u = (axis + 1) % 3, v = (axis + 2) % 3;
        for (const auto &wall : obstacles) {
            if (!intersectsAxis(moving, wall, u) || !intersectsAxis(moving, wall, v))
                continue;
            const float lo = moving.min[axis], hi = moving.max[axis];
            const float wallLo = wall.min[axis], wallHi = wall.max[axis];
            if (step > 0) {
                if (hi <= wallLo)
                    step = std::min(step, wallLo - hi);
                else if (lo < wallHi && (lo + hi) < (wallLo + wallHi))
                    step = 0; // Initial overlap: block motion deeper into the obstacle.
            } else if (step < 0) {
                if (lo >= wallHi)
                    step = std::max(step, wallHi - lo);
                else if (hi > wallLo && (lo + hi) > (wallLo + wallHi))
                    step = 0;
            }
        }
        moving.min[axis] += step;
        moving.max[axis] += step;
        if (velocity && step != desired[axis])
            (*velocity)[axis] = 0;
        applied[axis] = step;
    }
    object.transform.position = applied == desired ? target : original + glm::inverse(basis) * applied;
}
void setPosition(Scene &s, const Id &id, Vec3 target) {
    sweep(s, id, target, nullptr);
}
void step(Scene &s) {
    constexpr float dt = float(fixedStep);
    for (auto &[id, m] : s.motion) {
        if (!s.enabled(id))
            continue;
        auto &object = s.at(id);
        const Vec3 acceleration = m.acceleration + (m.useGravity ? s.gravity : Vec3(0));
        // Exact displacement for constant acceleration over one tick.
        Vec3 delta = dt * (m.velocity + .5f * dt * acceleration);
        if (!object.parent.empty()) {
            auto basis = glm::mat3(s.world(object.parent));
            auto det = glm::determinant(basis);
            if (!std::isfinite(det) || det == 0.f)
                continue;
            delta = glm::inverse(basis) * delta;
        }
        m.velocity += dt * acceleration;
        sweep(s, id, object.transform.position + delta, &m.velocity);
    }
}
} // namespace Dov::Physics
