#include <DovEngine/Physics.hpp>
#include <cmath>
namespace Dov::Physics {
std::optional<RayHit> raycast(const Scene &scene, Vec3 origin, Vec3 direction, float distance,
                              const Id &ignore) {
    float length = glm::length(direction);
    if (!(length > 1e-8f && distance > 0 && std::isfinite(length) && std::isfinite(distance)))
        return {};
    direction /= length;
    std::optional<RayHit> result;
    for (auto &[id, c] : scene.collisions) {
        if (!c.enabled || c.trigger || id == ignore || !scene.enabled(id))
            continue;
        auto world = scene.world(id);
        for (auto &box : c.boxes)
            for (auto &part : box.parts) {
                // Transform the ray without renormalizing to preserve world-space distances.
                auto matrix = world * box.pose.matrix() * part.basis;
                if (glm::determinant(matrix) == 0)
                    continue;
                auto inv = glm::inverse(matrix);
                Vec3 p(inv * glm::vec4(origin, 1)), v = glm::mat3(inv) * direction;
                float enter = 0, exit = distance;
                auto clip = [&](Vec3 n, Vec3 point) {
                    float gap = glm::dot(n, point - p), speed = glm::dot(n, v);
                    if (speed == 0)
                        return gap >= 0;
                    if (speed < 0)
                        enter = std::max(enter, gap / speed);
                    else
                        exit = std::min(exit, gap / speed);
                    return enter <= exit;
                };
                bool hit = true;
                for (int axis = 0; axis < 3 && hit; axis++) {
                    Vec3 n(0);
                    n[axis] = 1;
                    hit = clip(n, n * .5f) && clip(-n, n * -.5f);
                }
                if (hit && part.shape != Shape::Box) {
                    auto &h = hull(part.shape);
                    for (auto &f : h.faces) {
                        auto a = h.points[f[0]];
                        auto n = glm::cross(h.points[f[1]] - a, h.points[f[2]] - a);
                        if (glm::dot(n, a) < 0)
                            n = -n;
                        if (!clip(n, a)) {
                            hit = false;
                            break;
                        }
                    }
                }
                if (hit) {
                    distance = enter;
                    result = RayHit{id, enter};
                }
            }
    }
    return result;
}
} // namespace Dov::Physics
