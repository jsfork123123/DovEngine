#include "Shadows.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
namespace Dov {
void shadowMap(Frame &f, Vec3 sun, std::span<const std::array<Vec3, 3>> casters) {
    constexpr int size = 384;
    if ((f.vertices.empty() && f.batches.empty()) || f.texels.size() + size * size + 16 > 32 * 1024 * 1024)
        return;
    Vec3 horizontal = glm::normalize(glm::cross(std::abs(sun.y) < .98f ? Vec3(0, 1, 0) : Vec3(1, 0, 0), sun));
    Vec3 vertical = glm::cross(sun, horizontal);
    glm::mat3 basis = glm::transpose(glm::mat3(horizontal, vertical, sun));
    Vec3 low(1.e20f), high(-1.e20f);
    size_t count = 0;
    for (auto &v : f.vertices)
        if (v.surface.x >= 0) {
            auto p = basis * v.position;
            low = glm::min(low, p);
            high = glm::max(high, p);
            count++;
        }
    for (auto &batch : f.batches)
        for (auto &instance : batch.instances)
            if (instance.surface.x >= 0) {
                for (auto &v : batch.mesh->vertices) {
                    auto p = basis * Vec3(instance.model * glm::vec4(v.position, 1));
                    low = glm::min(low, p);
                    high = glm::max(high, p);
                    ++count;
                }
            }
    if (!count)
        return;
    float extent = std::max({high.x - low.x, high.y - low.y, .01f});
    float scale = (size - 4) / extent;
    if (!std::isfinite(scale) || scale <= 0)
        return;
    // Keep an extra border for filtering. Z increases towards the light.
    auto map = [&](Vec3 p) { return (basis * p - low) * scale + Vec3(2, 2, 0); };
    std::vector<float> z(size * size, -1.e20f);
    auto edge = [](Vec3 a, Vec3 b) { return a.x * b.y - a.y * b.x; };
    for (const auto &tri : casters) {
        Vec3 a = map(tri[0]), b = map(tri[1]), c = map(tri[2]);
        Vec3 mn = glm::min(a, glm::min(b, c)), mx = glm::max(a, glm::max(b, c));
        if (mx.x < 0 || mx.y < 0 || mn.x >= size || mn.y >= size)
            continue;
        Vec3 ab = b - a, ac = c - a;
        float area = edge(ab, ac);
        if (std::abs(area) < 1.e-6f)
            continue;
        for (int y = int(std::max(0.f, mn.y)); y <= int(std::min(float(size - 1), mx.y)); y++) {
            for (int x = int(std::max(0.f, mn.x)); x <= int(std::min(float(size - 1), mx.x)); x++) {
                auto ap = Vec3(x + .5f, y + .5f, 0) - a;
                float u = edge(ap, ac) / area, v = edge(ab, ap) / area;
                if (u >= 0 && v >= 0 && u + v <= 1)
                    z[y * size + x] = std::max(z[y * size + x], a.z + u * ab.z + v * ac.z);
            }
        }
    }
    f.texels[0] = uint32_t(f.texels.size());
    f.texels.push_back(size);
    for (Vec3 v : {horizontal * scale, vertical * scale, sun * scale, Vec3(2, 2, 0) - low * scale})
        for (int i = 0; i < 3; i++)
            f.texels.push_back(std::bit_cast<uint32_t>(v[i]));
    for (auto d : z)
        f.texels.push_back(std::bit_cast<uint32_t>(d));
}
} // namespace Dov
