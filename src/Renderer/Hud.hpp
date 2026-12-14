#pragma once
#include <DovEngine/RHI.hpp>
#include <cctype>
namespace Dov {
// Five columns per glyph, LSB at the top. Use the same overlay stream as the viewport tools.
inline glm::uvec3 textPixels(Frame &frame, std::string_view text, Vec3 ink, unsigned background) {
    static constexpr std::string_view chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-:/.[ ]";
    static constexpr unsigned char font[][5] = {{126, 9, 9, 9, 126},
                                                {127, 73, 73, 73, 54},
                                                {62, 65, 65, 65, 34},
                                                {127, 65, 65, 65, 62},
                                                {127, 73, 73, 73, 65},
                                                {127, 9, 9, 9, 1},
                                                {62, 65, 73, 73, 122},
                                                {127, 8, 8, 8, 127},
                                                {65, 65, 127, 65, 65},
                                                {32, 64, 65, 63, 1},
                                                {127, 8, 20, 34, 65},
                                                {127, 64, 64, 64, 64},
                                                {127, 2, 12, 2, 127},
                                                {127, 4, 8, 16, 127},
                                                {62, 65, 65, 65, 62},
                                                {127, 9, 9, 9, 6},
                                                {62, 65, 81, 33, 94},
                                                {127, 9, 25, 41, 70},
                                                {70, 73, 73, 73, 49},
                                                {1, 1, 127, 1, 1},
                                                {63, 64, 64, 64, 63},
                                                {31, 32, 64, 32, 31},
                                                {127, 32, 24, 32, 127},
                                                {99, 20, 8, 20, 99},
                                                {7, 8, 112, 8, 7},
                                                {97, 81, 73, 69, 67},
                                                {62, 81, 73, 69, 62},
                                                {0, 66, 127, 64, 0},
                                                {98, 81, 73, 73, 70},
                                                {34, 65, 73, 73, 54},
                                                {24, 20, 18, 127, 16},
                                                {39, 69, 69, 69, 57},
                                                {62, 73, 73, 73, 50},
                                                {1, 113, 9, 5, 3},
                                                {54, 73, 73, 73, 54},
                                                {38, 73, 73, 73, 62},
                                                {8, 8, 62, 8, 8},
                                                {8, 8, 8, 8, 8},
                                                {0, 0, 36, 0, 0},
                                                {32, 16, 8, 4, 2},
                                                {0, 96, 96, 0, 0},
                                                {0, 127, 65, 65, 0},
                                                {},
                                                {0, 65, 65, 127, 0}};
    static_assert(std::size(font) == chars.size());
    unsigned w = unsigned(text.size()) * 6 + 3, h = 11;
    glm::uvec3 range{uint32_t(frame.texels.size()), w, h};
    frame.texels.resize(range.x + w * h, background);
    auto color = glm::packUnorm4x8(glm::vec4(ink, 1));
    for (size_t i = 0; i < text.size(); i++) {
        auto k = chars.find(char(std::toupper(static_cast<unsigned char>(text[i]))));
        if (k == chars.npos)
            continue;
        for (unsigned x = 0; x < 5; x++)
            for (unsigned y = 0; y < 7; y++)
                if (font[k][x] & (1 << y))
                    frame.texels[range.x + (2 + y) * w + 2 + 6 * i + x] = color;
    }
    return range;
}
inline void drawHud(Frame &frame, const HudLine &label, float aspect) {
    bool cross = label.text == "+";
    auto range = textPixels(frame,label.text,label.color,cross ? 0u : 0xef1c1411u);
    float width = label.size * range.y / range.z / aspect;
    for (int k : {0, 1, 3, 3, 2, 0}) {
        glm::vec2 uv{float(k & 1), float(k >> 1)};
        Vec3 p{2 * (label.x + width * (uv.x - (cross ? .5f : 0.f))) - 1,
               1 - 2 * (label.y + label.size * (uv.y - (cross ? .5f : 0.f))), 0};
        frame.vertices.push_back({p, Vec3(1), uv, range, {}, {-3, 0}});
    }
}
} // namespace Dov
