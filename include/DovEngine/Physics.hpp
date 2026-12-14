#pragma once
#include "Scene.hpp"
namespace Dov::Physics {
inline constexpr double fixedStep = 1.0 / 60.0;
void step(Scene &scene);
struct Aabb {
    Vec3 min, max;
};
// World-space conservative bounds of a local unit box centered on the object.
Aabb bounds(const Scene &scene, const Id &id);
// Face contact is not penetration.
bool overlaps(const Aabb &a, const Aabb &b);
// Sweep position on world axes against enabled Collision objects.
// Target is a local position, like Transform::position.
void setPosition(Scene &scene, const Id &id, Vec3 target);
} // namespace Dov::Physics
