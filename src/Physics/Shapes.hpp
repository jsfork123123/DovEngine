#pragma once
#include <DovEngine/Physics.hpp>
#include <cfloat>
namespace Dov::Physics {
struct Solid {
    Aabb box{Vec3(FLT_MAX), Vec3(-FLT_MAX)};
    std::vector<Vec3> points, normals, edges;
    float friction;
};
inline bool eligible(const Collision &a, const Collision &b) {
    return a.layer < 16 && b.layer < 16 && (a.mask & (1u << b.layer)) && (b.mask & (1u << a.layer));
}
void append(std::vector<Solid> &out, const Mat4 &world, const Collision &collision);
std::pair<float, float> project(const Solid &solid, Vec3 axis);
bool ancestor(const Scene &scene, const Id &a, const Id &b);
void moveCharacter(Scene &scene, const Id &id, Vec3 target);
void stepLegacy(Scene &scene);
} // namespace Dov::Physics
