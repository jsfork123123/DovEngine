#pragma once
#include "Scene.hpp"
namespace Dov::Physics {
inline constexpr double fixedStep = 1.0 / 60.0;
struct ContactPair {
    Id a, b;
    bool trigger;
    auto operator<=>(const ContactPair &) const = default;
};
// The optional list receives collider pairs touched during the tick.
void step(Scene &scene, std::vector<ContactPair> *pairs = nullptr);
struct RayHit { Id id; float distance; };
std::optional<RayHit> raycast(const Scene &scene, Vec3 origin, Vec3 direction, float distance, const Id &ignore = {});
struct Aabb {
    Vec3 min, max;
};
struct Hull {
    std::vector<Vec3> points;
    std::vector<std::vector<unsigned>> faces;
};
const Hull &hull(Shape shape);
void merge(Collision &collision, std::vector<size_t> selection);
// World-space bounds of all collider parts.
Aabb bounds(const Scene &scene, const Id &id);
// Face contact is not penetration.
bool overlaps(const Aabb &a, const Aabb &b);
// Sweep position on world axes against enabled Collision objects.
// Target is a local position, like Transform::position.
void setPosition(Scene &scene, const Id &id, Vec3 target);
} // namespace Dov::Physics
