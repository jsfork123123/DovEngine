#include "Shapes.hpp"
#include <algorithm>
#include <cmath>
#include <set>

namespace Dov::Physics {
namespace {
constexpr float skin = .001f;
constexpr float sleepTime = .6f;
struct Contact {
    Vec3 normal, point;
    float depth;
};
struct SweepHit {
    Vec3 normal{0};
    float fraction = 1;
    Id object;
};

template <class Check> bool axes(const Solid &a, const Solid &b, Check check) {
    for (auto n : a.normals)
        if (!check(n))
            return false;
    for (auto n : b.normals)
        if (!check(n))
            return false;
    for (auto u : a.edges)
        for (auto v : b.edges) {
            auto cross = glm::cross(u, v);
            auto length = glm::length(cross);
            if (length > 1e-5f && !check(cross / length))
                return false;
        }
    return true;
}
bool near(const Aabb &a, const Aabb &b) {
    return glm::all(glm::lessThanEqual(a.min, b.max + Vec3(skin))) &&
           glm::all(glm::lessThanEqual(b.min, a.max + Vec3(skin)));
}
Vec3 support(const Solid &shape, Vec3 n) {
    auto limit = project(shape, n).second;
    Vec3 point(0);
    int count = 0;
    for (auto p : shape.points)
        if (glm::dot(p, n) >= limit - skin) {
            point += p;
            ++count;
        }
    return point / float(std::max(1, count));
}
std::optional<Contact> contact(const Solid &a, const Solid &b) {
    if (!near(a.box, b.box))
        return {};
    Contact hit{Vec3(0), Vec3(0), FLT_MAX};
    if (!axes(a, b,
              [&](Vec3 n) {
                  auto [lo, hi] = project(a, n);
                  auto [l, r] = project(b, n);
                  if (hi < l - skin || r < lo - skin)
                      return false;
                  float positive = hi - l, negative = r - lo;
                  if (std::min(positive, negative) < hit.depth) {
                      hit.depth = std::min(positive, negative);
                      hit.normal = positive <= negative ? n : -n;
                  }
                  return true;
              }) ||
        hit.depth == FLT_MAX)
        return {};
    hit.point = (support(a, hit.normal) + support(b, -hit.normal)) * .5f;
    // Aligned faces use the middle of the overlap, so a wide floor doesn't tip a small box.
    for (int axis = 0; axis < 3; ++axis)
        if (std::abs(hit.normal[axis]) > .9999f)
            for (int tangent = 0; tangent < 3; ++tangent)
                if (tangent != axis)
                    hit.point[tangent] = (std::max(a.box.min[tangent], b.box.min[tangent]) +
                                          std::min(a.box.max[tangent], b.box.max[tangent])) *
                                         .5f;
    return hit;
}
void sweep(const Solid &a, const Solid &b, Vec3 delta, SweepHit &hit) {
    Aabb swept{a.box.min + glm::min(delta, Vec3(0)), a.box.max + glm::max(delta, Vec3(0))};
    if (!near(swept, b.box))
        return;
    float enter = -FLT_MAX, leave = hit.fraction;
    Vec3 normal(0);
    if (!axes(a, b, [&](Vec3 n) {
            auto [lo, hi] = project(a, n);
            auto [l, r] = project(b, n);
            const float vel = glm::dot(delta, n);
            if (std::abs(vel) < 1e-7f)
                return hi > l + 1e-6f && r > lo + 1e-6f;
            const float in = vel > 0 ? (l - hi) / vel : (r - lo) / vel;
            const float out = vel > 0 ? (r - lo) / vel : (l - hi) / vel;
            if (in > enter) {
                enter = in;
                normal = vel > 0 ? -n : n;
            }
            leave = std::min(leave, out);
            return enter <= leave && leave > 0;
        }))
        return;
    if (enter >= -1e-4f && enter < hit.fraction) {
        hit = {normal, std::max(0.f, enter)};
    } else if (enter < 0 && hit.fraction > 0) {
        auto initial = contact(a, b);
        if (initial && initial->depth >= 0 && glm::dot(delta, initial->normal) > 1e-6f)
            hit = {-initial->normal, 0};
    }
}
bool worldDelta(Scene &s, const Id &id, Vec3 delta) {
    auto &object = s.at(id);
    if (!object.parent.empty()) {
        auto basis = glm::mat3(s.world(object.parent));
        if (std::abs(glm::determinant(basis)) < 1e-10f)
            return false;
        delta = glm::inverse(basis) * delta;
    }
    object.transform.position += delta;
    return true;
}
BodyMode mode(const Scene &s, const Id &id) {
    auto b = s.bodies.find(id);
    return b == s.bodies.end() ? BodyMode::Static : b->second.mode;
}
SweepHit cast(Scene &s, const Id &id, Vec3 delta, bool fixedOnly) {
    SweepHit result;
    auto c = s.collisions.find(id);
    if (c == s.collisions.end() || !c->second.enabled || c->second.trigger)
        return result;
    std::vector<Solid> moving;
    append(moving, s.world(id), c->second);
    for (auto &[other, shape] : s.collisions) {
        if (other == id || !shape.enabled || shape.trigger || !eligible(c->second, shape) ||
            !s.enabled(other) || ancestor(s, id, other) || ancestor(s, other, id) ||
            (fixedOnly && mode(s, other) != BodyMode::Static))
            continue;
        std::vector<Solid> parts;
        append(parts, s.world(other), shape);
        for (const auto &a : moving)
            for (const auto &b : parts) {
                float prior = result.fraction;
                sweep(a, b, delta, result);
                if (result.fraction < prior)
                    result.object = other;
            }
    }
    return result;
}
// A kinematic drive can push a dynamic body only as far as the latter can travel
// before reaching fixed geometry. This keeps a drive from squeezing a crate through a wall.
Vec3 kinematicTravel(Scene &s, const Id &id, Vec3 delta) {
    float fraction = cast(s, id, delta, true).fraction;
    auto c = s.collisions.find(id);
    if (fraction <= 0 || c == s.collisions.end() || !c->second.enabled || c->second.trigger)
        return delta * fraction;
    std::vector<Solid> moving;
    append(moving, s.world(id), c->second);
    for (auto &[other, shape] : s.collisions) {
        if (mode(s, other) != BodyMode::Dynamic || !shape.enabled || shape.trigger || !s.enabled(other) ||
            !eligible(c->second, shape) || ancestor(s, id, other) || ancestor(s, other, id))
            continue;
        SweepHit hit;
        hit.fraction = fraction;
        std::vector<Solid> parts;
        append(parts, s.world(other), shape);
        for (auto &a : moving)
            for (auto &b : parts)
                sweep(a, b, delta, hit);
        if (hit.fraction >= fraction)
            continue;
        float remainder = fraction - hit.fraction;
        fraction = hit.fraction + remainder * cast(s, other, delta * remainder, true).fraction;
    }
    return delta * fraction;
}
bool walkable(const RigidBody &body, Vec3 normal) {
    return normal.y >= std::cos(glm::radians(body.slope));
}
struct Proxy {
    Id id;
    const Collision *shape;
    std::vector<Solid> solids;
    Aabb box{Vec3(FLT_MAX), Vec3(-FLT_MAX)};
};
std::vector<Proxy> proxies(const Scene &s) {
    std::vector<Proxy> result;
    for (auto &[id, shape] : s.collisions) {
        if (!shape.enabled || !s.contains(id) || !s.enabled(id))
            continue;
        auto &proxy = result.emplace_back(Proxy{id, &shape});
        append(proxy.solids, s.world(id), shape);
        for (const auto &solid : proxy.solids) {
            proxy.box.min = glm::min(proxy.box.min, solid.box.min);
            proxy.box.max = glm::max(proxy.box.max, solid.box.max);
        }
    }
    std::sort(result.begin(), result.end(), [](auto &a, auto &b) {
        if (a.box.min.x != b.box.min.x)
            return a.box.min.x < b.box.min.x;
        return a.id < b.id;
    });
    return result;
}
struct Response {
    Id a, b;
    Contact hit;
    float friction, restitution;
    float normalImpulse = 0, bounce = 0;
    Vec3 frictionImpulse{0};
};
float inverseMass(const Scene &s, const Id &id) {
    auto m = s.motion.find(id);
    return mode(s, id) == BodyMode::Dynamic && m != s.motion.end() ? 1 / m->second.mass : 0;
}
Vec3 inverseInertia(const Scene &s, const Id &id, const Aabb &box) {
    auto size = glm::max(box.max - box.min, Vec3(.05f));
    auto sq = size * size;
    return 12 * inverseMass(s, id) / Vec3(sq.y + sq.z, sq.x + sq.z, sq.x + sq.y);
}
Vec3 linear(const Scene &s, const Id &id) {
    auto found = s.motion.find(id);
    return found != s.motion.end() && (mode(s, id) == BodyMode::Dynamic || mode(s, id) == BodyMode::Kinematic)
               ? found->second.velocity
               : Vec3(0);
}
Vec3 angular(const Scene &s, const Id &id) {
    auto b = s.bodies.find(id);
    return b != s.bodies.end() &&
                   (b->second.mode == BodyMode::Dynamic || b->second.mode == BodyMode::Kinematic)
               ? b->second.angularVelocity
               : Vec3(0);
}
void impulse(Scene &s, const Id &id, Vec3 offset, Vec3 change, float invMass, Vec3 inertia) {
    if (!invMass)
        return;
    s.motion.at(id).velocity += change * invMass;
    s.bodies.at(id).angularVelocity += inertia * glm::cross(offset, change);
}
struct Constraint {
    Response response;
    Vec3 ra, rb, ia, ib;
    float ma, mb;
    Vec3 relative(const Scene &s) const {
        return linear(s, response.b) + glm::cross(angular(s, response.b), rb) - linear(s, response.a) -
               glm::cross(angular(s, response.a), ra);
    }
    float effective(Vec3 axis) const {
        auto a = glm::cross(ra, axis), b = glm::cross(rb, axis);
        return ma + mb + glm::dot(a, ia * a) + glm::dot(b, ib * b);
    }
    void apply(Scene &s, Vec3 j) const {
        impulse(s, response.a, ra, -j, ma, ia);
        impulse(s, response.b, rb, j, mb, ib);
    }
    void solve(Scene &s) {
        auto &r = response;
        auto n = r.hit.normal;
        float j = (r.bounce - glm::dot(relative(s), n)) / effective(n);
        float next = std::max(0.f, r.normalImpulse + j);
        apply(s, n * (next - r.normalImpulse));
        r.normalImpulse = next;
        auto v = relative(s);
        auto tangent = v - n * glm::dot(v, n);
        float speed = glm::length(tangent);
        if (speed < 1e-6f)
            return;
        auto unit = tangent / speed;
        auto friction = r.frictionImpulse - tangent / effective(unit);
        auto length = glm::length(friction);
        auto maximum = r.friction * r.normalImpulse;
        if (length > maximum)
            friction *= maximum / length;
        apply(s, friction - r.frictionImpulse);
        r.frictionImpulse = friction;
    }
};
float elasticity(const Scene &s, const Id &id) {
    auto it = s.bodies.find(id);
    return it == s.bodies.end() ? 0.f : it->second.restitution;
}
void solveContacts(Scene &s, std::vector<ContactPair> *pairs, std::set<Id> &supported, bool solve) {
    auto sorted = proxies(s);
    std::vector<Constraint> constraints;
    for (size_t i = 0; i < sorted.size(); ++i)
        for (size_t j = i + 1; j < sorted.size(); ++j) {
            auto &a = sorted[i], &b = sorted[j];
            if (b.box.min.x > a.box.max.x + skin)
                break;
            bool trigger = a.shape->trigger || b.shape->trigger;
            float ma = inverseMass(s, a.id), mb = inverseMass(s, b.id);
            if ((!pairs && (trigger || ma + mb == 0)) || !near(a.box, b.box) ||
                !eligible(*a.shape, *b.shape) || ancestor(s, a.id, b.id) || ancestor(s, b.id, a.id))
                continue;
            std::optional<Contact> hit;
            for (auto &u : a.solids)
                for (auto &v : b.solids)
                    if (auto h = contact(u, v); h && (!hit || h->depth > hit->depth))
                        hit = h;
            if (!hit)
                continue;
            if (pairs && (!trigger || hit->depth > 0))
                pairs->push_back({std::min(a.id, b.id), std::max(a.id, b.id), trigger});
            if (!solve || trigger || ma + mb == 0)
                continue;
            if (hit->normal.y < -.4f)
                supported.insert(a.id);
            if (hit->normal.y > .4f)
                supported.insert(b.id);
            Constraint c{{a.id, b.id, *hit, std::max(a.shape->friction, b.shape->friction),
                          std::max(elasticity(s, a.id), elasticity(s, b.id))},
                         hit->point - Vec3(s.world(a.id)[3]),
                         hit->point - Vec3(s.world(b.id)[3]),
                         inverseInertia(s, a.id, a.box),
                         inverseInertia(s, b.id, b.box),
                         ma,
                         mb};
            float speed = glm::dot(c.relative(s), hit->normal);
            if (speed < -.75f)
                c.response.bounce = -speed * c.response.restitution;
            constraints.push_back(c);
        }
    for (int iter = 0; iter < 10; ++iter)
        for (auto &c : constraints)
            c.solve(s);
    for (auto &c : constraints) {
        auto &r = c.response;
        auto correction = r.hit.normal * (std::max(0.f, r.hit.depth - .0005f) * .65f / (c.ma + c.mb));
        if (c.ma)
            worldDelta(s, r.a, -correction * c.ma);
        if (c.mb)
            worldDelta(s, r.b, correction * c.mb);
    }
}

void rotate(Scene &s, const Id &id, Vec3 w, float dt) {
    float speed = glm::length(w);
    if (speed < 1e-6f)
        return;
    auto &object = s.at(id);
    Vec3 axis = w / speed;
    if (!object.parent.empty()) {
        auto basis = glm::mat3(s.world(object.parent));
        if (std::abs(glm::determinant(basis)) < 1e-10f)
            return;
        axis = glm::normalize(glm::inverse(basis) * axis);
    }
    auto rotation = glm::angleAxis(speed * dt, axis) * glm::quat(glm::radians(object.transform.rotation));
    object.transform.rotation = glm::degrees(glm::eulerAngles(glm::normalize(rotation)));
}
} // namespace

void moveCharacter(Scene &s, const Id &id, Vec3 target) {
    auto &b = s.bodies.at(id);
    auto &object = s.at(id);
    auto start = object.transform.position;
    auto delta = target - start;
    if (!object.parent.empty())
        delta = glm::mat3(s.world(object.parent)) * delta;
    bool wasGrounded = b.grounded;
    b.grounded = false;
    for (int i = 0; i < 4 && glm::length(delta) > 1e-6f; ++i) {
        auto hit = cast(s, id, delta, false);
        if ((wasGrounded || b.grounded) && hit.fraction < 1 && !walkable(b, hit.normal) &&
            std::abs(hit.normal.y) < .6f && delta.y <= 0 && b.stepHeight > 0) {
            const auto beforeStep = object.transform.position;
            Vec3 up(0, b.stepHeight, 0), across(delta.x, 0, delta.z);
            if (cast(s, id, up, false).fraction == 1 && worldDelta(s, id, up)) {
                if (cast(s, id, across, false).fraction == 1 && worldDelta(s, id, across)) {
                    Vec3 down(0, -b.stepHeight - .06f, 0);
                    auto floor = cast(s, id, down, false);
                    if (floor.fraction < 1 && walkable(b, floor.normal)) {
                        worldDelta(s, id, down * floor.fraction);
                        b.grounded = true;
                        break;
                    }
                }
                object.transform.position = beforeStep;
            }
        }
        if (!worldDelta(s, id, delta * hit.fraction) || hit.fraction == 1)
            break;
        if (walkable(b, hit.normal))
            b.grounded = true;
        if (auto m = s.motion.find(id);
            m != s.motion.end() && hit.normal.y < -.2f && m->second.velocity.y > 0)
            m->second.velocity.y = 0;
        delta *= 1 - hit.fraction;
        auto n = hit.normal;
        if (!walkable(b, n) && n.y > 0 && n.y < .999f)
            n = glm::normalize(Vec3(n.x, 0, n.z));
        delta -= n * std::min(0.f, glm::dot(n, delta));
    }
    const auto m = s.motion.find(id);
    if (!b.grounded && (m == s.motion.end() || m->second.velocity.y <= 0)) {
        Vec3 probe(0, wasGrounded ? -.06f : -skin, 0);
        auto floor = cast(s, id, probe, false);
        if (floor.fraction < 1 && walkable(b, floor.normal)) {
            b.grounded = true;
            worldDelta(s, id, probe * floor.fraction);
        }
    }
    if (b.grounded && m != s.motion.end() && m->second.velocity.y < 0)
        m->second.velocity.y = 0;
}

void step(Scene &s, std::vector<ContactPair> *pairs) {
    if (pairs)
        pairs->clear();
    stepLegacy(s);
    std::set<Id> supported;
    if (s.bodies.empty()) {
        if (pairs) {
            solveContacts(s, pairs, supported, false);
            std::sort(pairs->begin(), pairs->end());
        }
        return;
    }
    constexpr float dt = float(fixedStep);
    int substeps = 4;
    for (auto &[id, b] : s.bodies)
        if (b.continuous && s.enabled(id) && s.motion.contains(id)) {
            const auto &m = s.motion.at(id);
            auto travel = glm::length(m.velocity + m.impulse / m.mass) * dt;
            if (std::isfinite(travel))
                substeps = std::max(substeps, int(std::clamp(std::ceil(travel / .1f), 4.f, 16.f)));
        }
    const float h = dt / substeps;
    for (int i = 0; i < substeps; ++i) {
        supported.clear();
        std::map<Id, std::pair<Id, Vec3>> riders;
        for (auto &[id, body] : s.bodies) {
            if (body.mode != BodyMode::Character || !body.grounded || !s.enabled(id) ||
                !s.motion.contains(id) || s.motion.at(id).velocity.y > .001f)
                continue;
            auto floor = cast(s, id, Vec3(0, -.07f, 0), false);
            if (!floor.object.empty() && walkable(body, floor.normal) &&
                mode(s, floor.object) == BodyMode::Kinematic)
                riders[id] = {floor.object, Vec3(s.world(floor.object)[3])};
        }
        std::map<Id, Vec3> drives;
        for (auto &[id, b] : s.bodies) {
            auto motion = s.motion.find(id);
            if (motion == s.motion.end() || !s.enabled(id) || b.mode == BodyMode::Static ||
                b.mode == BodyMode::Character)
                continue;
            auto &m = motion->second;
            auto &object = s.at(id);
            if (b.mode == BodyMode::Dynamic && b.allowSleep && b.idle >= sleepTime &&
                glm::dot(m.velocity, m.velocity) < .0001f &&
                glm::dot(b.angularVelocity, b.angularVelocity) < .0001f && s.appliedForce(id, m.force) == Vec3(0) &&
                m.impulse == Vec3(0) && m.acceleration == Vec3(0) && b.torque == Vec3(0))
                continue;
            Vec3 acceleration(0);
            if (b.mode != BodyMode::Kinematic) {
                acceleration = m.acceleration + s.appliedForce(id, m.force) / m.mass + (m.useGravity ? s.gravity : Vec3(0));
                m.velocity += m.impulse / m.mass;
                m.impulse = Vec3(0);
            }
            auto delta = h * (m.velocity + .5f * h * acceleration);
            m.velocity += h * acceleration;
            if (b.mode == BodyMode::Kinematic) {
                drives.emplace(id, m.velocity);
                delta = kinematicTravel(s, id, delta);
                m.velocity = delta / h;
            } else if (b.continuous)
                delta *= cast(s, id, delta, true).fraction;
            worldDelta(s, id, delta);
            if (b.mode == BodyMode::Dynamic && b.torque != Vec3(0)) {
                auto box = bounds(s, id);
                b.angularVelocity += h * inverseInertia(s, id, box) * b.torque;
            }
            rotate(s, id, b.angularVelocity, h);
        }
        for (auto &[id, body] : s.bodies) {
            if (body.mode != BodyMode::Character || !s.enabled(id) || !s.motion.contains(id))
                continue;
            auto &m = s.motion.at(id);
            auto &object = s.at(id);
            auto acceleration = m.acceleration + s.appliedForce(id, m.force) / m.mass + (m.useGravity ? s.gravity : Vec3(0));
            m.velocity += m.impulse / m.mass;
            m.impulse = Vec3(0);
            auto delta = h * (m.velocity + .5f * h * acceleration);
            m.velocity += h * acceleration;
            if (auto rider = riders.find(id); rider != riders.end()) {
                auto &[platform, oldPosition] = rider->second;
                delta += Vec3(s.world(platform)[3]) - oldPosition;
            }
            if (!object.parent.empty()) {
                auto basis = glm::mat3(s.world(object.parent));
                if (std::abs(glm::determinant(basis)) < 1e-10f)
                    continue;
                delta = glm::inverse(basis) * delta;
            }
            moveCharacter(s, id, object.transform.position + delta);
        }
        solveContacts(s, pairs, supported, true);
        for (const auto &[id, velocity] : drives)
            s.motion.at(id).velocity = velocity;
    }
    for (auto &[id, b] : s.bodies) {
        if (!b.allowSleep || b.mode != BodyMode::Dynamic || !s.motion.contains(id) ||
            !supported.contains(id)) {
            b.idle = 0;
            continue;
        }
        auto &m = s.motion.at(id);
        if (glm::length(m.velocity) < .015f && glm::length(b.angularVelocity) < .02f && s.appliedForce(id, m.force) == Vec3(0) &&
            m.acceleration == Vec3(0) && b.torque == Vec3(0)) {
            b.idle = std::min(sleepTime, b.idle + dt);
            if (b.idle >= sleepTime)
                m.velocity = b.angularVelocity = Vec3(0);
        } else
            b.idle = 0;
    }
    if (pairs) {
        std::sort(pairs->begin(), pairs->end());
        pairs->erase(std::unique(pairs->begin(), pairs->end()), pairs->end());
    }
}
} // namespace Dov::Physics
