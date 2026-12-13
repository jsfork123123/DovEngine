#pragma once
#include <DovEngine/Assets.hpp>
#include <algorithm>
#include <cmath>

namespace Dov::Mip {
inline float linear(float v) {
    return v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f);
}
inline float encoded(float v) {
    return v <= .0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.f / 2.4f) - .055f;
}
// Average in linear space. Integer endpoints also cover the last row/column of odd maps.
inline Assets::Texture reduce(const Assets::Texture &src, bool srgb) {
    static const auto lut = [] {
        std::array<float, 256> a{};
        for (int i = 0; i < 256; ++i)
            a[i] = linear(i / 255.f);
        return a;
    }();
    int w = std::max(1, src.width / 2), h = std::max(1, src.height / 2);
    Assets::Texture out{w, h, std::vector<uint32_t>(w * h)};
    if (!src.radiance.empty())
        out.radiance.resize(w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            glm::vec4 light(0);
            float sum[4]{};
            int count = 0;
            for (int j = y * src.height / h; j < (y + 1) * src.height / h; j++)
                for (int i = x * src.width / w; i < (x + 1) * src.width / w; i++) {
                    if (!src.radiance.empty())
                        light += src.radiance[j * src.width + i];
                    uint32_t p = src.rgba[j * src.width + i];
                    for (int k = 0; k < 4; k++) {
                        auto byte = (p >> (k * 8)) & 255;
                        sum[k] += srgb && k < 3 ? lut[byte] : byte / 255.f;
                    }
                    ++count;
                }
            if (count && !out.radiance.empty())
                out.radiance[y * w + x] = light / float(count);
            for (int k = 0; k < 4; k++) {
                float v = sum[k] / count;
                if (srgb && k < 3)
                    v = encoded(v);
                out.rgba[y * w + x] |= uint32_t(std::clamp(v, 0.f, 1.f) * 255 + .5f) << (k * 8);
            }
        }
    return out;
}
// Simple opaque BC1 encoder. Edge texels are replicated for partial blocks.
inline void bc1(const Assets::Texture &src, uint32_t *dst) {
    auto rgb = [](uint32_t p) { return Vec3(p & 255, (p >> 8) & 255, (p >> 16) & 255); };
    auto pack = [](Vec3 c) {
        return (uint32_t(c.r / 8) << 11) | (uint32_t(c.g / 4) << 5) | uint32_t(c.b / 8);
    };
    auto unpack = [](uint32_t c) {
        return Vec3((c >> 11) * 255.f / 31, ((c >> 5) & 63) * 255.f / 63, (c & 31) * 255.f / 31);
    };
    for (int y = 0; y < src.height; y += 4)
        for (int x = 0; x < src.width; x += 4) {
            Vec3 colors[16], lo(255), hi(0);
            for (int i = 0; i < 16; ++i) {
                auto c = colors[i] = rgb(src.rgba[std::min(y + i / 4, src.height - 1) * src.width +
                                                  std::min(x + i % 4, src.width - 1)]);
                lo = glm::min(lo, c);
                hi = glm::max(hi, c);
            }
            int axis = 0;
            for (int i : {1, 2})
                if (hi[i] - lo[i] > hi[axis] - lo[axis])
                    axis = i;
            for (auto c : colors)
                if (c[axis] == lo[axis]) {
                    lo = c;
                    break;
                }
            for (auto c : colors)
                if (c[axis] == hi[axis]) {
                    hi = c;
                    break;
                }
            auto a = pack(hi), b = pack(lo);
            if (a < b)
                std::swap(a, b);
            if (a == b) {
                if (a < 65535)
                    ++a;
                else
                    --b;
            }
            *dst++ = a | (b << 16);
            auto u = unpack(a), v = unpack(b);
            Vec3 palette[] = {u, v, (2.f * u + v) / 3.f, (u + 2.f * v) / 3.f};
            uint32_t bits = 0;
            for (int i = 0; i < 16; i++) {
                int best = 0;
                float error = 1.e7f;
                for (int j = 0; j < 4; j++) {
                    auto d = colors[i] - palette[j];
                    if (glm::dot(d, d) < error) {
                        best = j;
                        error = glm::dot(d, d);
                    }
                }
                bits |= uint32_t(best) << (2 * i);
            }
            *dst++ = bits;
        }
}
} // namespace Dov::Mip
