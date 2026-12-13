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

namespace Dov {
// Shadow transforms and split distances are small per-light constants.
// Depth samples stay on the device. All matrices use the engine's GL clip space.
void addShadows(Frame &f, const Camera &camera, const Mat4 &world, const ShadowSettings &settings,
                const Light &light, const Mat4 &transform, size_t index) {
    const unsigned count = light.type == 1 ? 6 : light.type == 2 ? 1 : 3;
    if (f.shadowViews.size() + count > 64)
        return;
    auto scalar = [&](float v) { f.texels.push_back(std::bit_cast<uint32_t>(v)); };
    size_t base = 15 + 16 * index;
    f.texels[base + 13] = uint32_t(f.texels.size());
    f.texels.push_back(uint32_t(f.shadowViews.size()));
    auto forward = -glm::normalize(Vec3(world[2]));
    for (int i = 0; i < 3; i++)
        scalar(forward[i]);
    scalar(settings.bias);
    scalar(settings.normalBias);
    f.texels.push_back(std::clamp(settings.filter, 0, 3));
    scalar(settings.distance);
    auto add = [&](Mat4 vp, float split) {
        f.shadowViews.push_back(vp);
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                scalar(vp[i][j]);
        scalar(split);
    };
    auto axis = glm::normalize(Vec3(transform[2]));
    auto up = [](Vec3 dir) { return std::abs(dir.y) < .98f ? Vec3(0, 1, 0) : Vec3(0, 0, 1); };
    if (light.type) {
        Vec3 pos(transform[3]);
        auto proj = glm::perspective(glm::radians(light.type == 1 ? 90.f : 2 * light.outer), 1.f,
                                     std::min(.05f, light.range * .05f), light.range);
        if (light.type == 2)
            add(proj * glm::lookAt(pos, pos - axis, up(axis)), light.range);
        else
            for (int i = 0; i < 6; i++) {
                Vec3 dir(0);
                dir[i / 2] = i % 2 ? -1.f : 1.f;
                add(proj * glm::lookAt(pos, pos + dir, up(dir)), light.range);
            }
        return;
    }
    auto inverse = glm::inverse(f.vp);
    float start = camera.nearPlane;
    float end = std::max(start + .01f, std::min(camera.farPlane, settings.distance));
    for (unsigned layer = 0; layer < 3; layer++) {
        float fraction = (layer + 1) / 3.f;
        float split = glm::mix(camera.nearPlane, end, fraction * fraction);
        Vec3 center = Vec3(world[3]) + forward * ((start + split) * .5f);
        float radius = .01f;
        for (float x : {-1.f, 1.f})
            for (float y : {-1.f, 1.f}) {
                auto a = inverse * glm::vec4(x, y, -1, 1), b = inverse * glm::vec4(x, y, 1, 1);
                for (float depth : {start, split}) {
                    float t = (depth - camera.nearPlane) / (camera.farPlane - camera.nearPlane);
                    Vec3 p = glm::mix(Vec3(a) / a.w, Vec3(b) / b.w, t);
                    radius = std::max(radius, glm::length(p - center));
                }
            }
        radius = std::ceil(radius * 16.f) / 16.f;
        auto view = glm::lookAt(center + axis * (end + radius), center, up(axis));
        auto vp = glm::ortho(-radius, radius, -radius, radius, .001f, end + 2 * radius) * view;
        auto origin = glm::vec2(vp[3]) * (.5f * f.shadowSize);
        auto correction = (glm::round(origin) - origin) * (2.f / f.shadowSize);
        vp[3].x += correction.x;
        vp[3].y += correction.y;
        add(vp, split);
        start = split;
    }
}
} // namespace Dov
