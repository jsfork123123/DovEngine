#include "Hud.hpp"
#include <DovEngine/Assets.hpp>
#include <DovEngine/GameUI.hpp>
#include <algorithm>
namespace Dov {
namespace {
using GameUI::Rect;
void quad(Frame &frame, Rect r, glm::uvec3 range, float opacity = 1) {
    for (int k : {0, 1, 3, 3, 2, 0}) {
        glm::vec2 uv(float(k & 1), float(k >> 1));
        auto point = glm::mix(r.min, r.max, uv);
        frame.vertices.push_back(
            {{2 * point.x - 1, 1 - 2 * point.y, 0}, Vec3(1), uv, range, {}, {-4, opacity}});
    }
}
void fill(Frame &frame, Rect r, Vec3 color, float alpha) {
    if (alpha <= 0 || r.max.x <= r.min.x || r.max.y <= r.min.y)
        return;
    auto offset = uint32_t(frame.texels.size());
    frame.texels.push_back(glm::packUnorm4x8(glm::vec4(color, alpha)));
    quad(frame, r, {offset, 1, 1});
}
void text(Frame &frame, Rect rect, std::string_view value, Vec3 ink, float height, float aspect,
          float opacity) {
    if (value.empty())
        return;
    auto range = textPixels(frame, value, ink, 0);
    height =
        std::min({height, rect.max.y - rect.min.y, (rect.max.x - rect.min.x) * aspect * range.z / range.y});
    if (height <= 0)
        return;
    glm::vec2 size(height * range.y / range.z / aspect, height);
    auto mid = (rect.min + rect.max) * .5f;
    quad(frame, {mid - size * .5f, mid + size * .5f}, range, opacity);
}
glm::uvec3 image(Frame &frame, const std::string &filename) {
    auto &source = Assets::texture(filename);
    int w = std::min(1024, source.width), h = std::min(1024, source.height);
    if (frame.texels.size() + size_t(w) * h > 8 * 1024 * 1024)
        return {};
    glm::uvec3 range(frame.texels.size(), w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            frame.texels.push_back(
                source.rgba[size_t(y * source.height / h) * source.width + x * source.width / w]);
    return range;
}
} // namespace
void drawCanvas(Frame &frame, const Scene &scene, float aspect) {
    if (scene.canvas.widgets.empty())
        return;
    auto first = frame.vertices.size();
    std::map<std::string, glm::uvec3> images;
    auto scale = GameUI::scale(scene.canvas, aspect);
    for (auto &w : scene.canvas.widgets) {
        if (!GameUI::visible(scene, w))
            continue;
        auto rect = GameUI::bounds(scene.canvas, w, aspect);
        auto color = w.color;
        if (w.kind == WidgetKind::Button) {
            if (scene.ui.pressed == w.id)
                color *= .72f;
            else if (scene.ui.hovered == w.id)
                color = glm::mix(color, Vec3(1), .18f);
            if (scene.ui.focused == w.id) {
                glm::vec2 stroke(2 * scale / aspect, 2 * scale);
                fill(frame, {rect.min - stroke, rect.max + stroke}, w.ink, 1);
            }
        }
        if (w.kind != WidgetKind::Text && w.kind != WidgetKind::Image)
            fill(frame, rect, color, w.opacity);
        if (w.kind == WidgetKind::Progress) {
            auto progress = scene.ui.progress.find(w.id);
            float value = progress == scene.ui.progress.end() ? w.progress : progress->second;
            auto edge = rect.max;
            edge.x = glm::mix(rect.min.x, edge.x, value);
            fill(frame, {rect.min, edge}, w.ink, w.opacity);
        }
        if (w.kind == WidgetKind::Image && !w.image.empty()) {
            auto [entry, added] = images.try_emplace(w.image);
            if (added) {
                try {
                    entry->second = image(frame, w.image);
                } catch (const std::exception &) { /* Missing textures keep the canvas usable in preview. */
                }
            }
            auto range = entry->second;
            if (range.y && range.z) {
                auto size = rect.max - rect.min;
                float ratio = float(range.y) / range.z;
                size.x = std::min(size.x, size.y * ratio / aspect);
                size.y = size.x * aspect / ratio;
                auto mid = (rect.min + rect.max) * .5f;
                quad(frame, {mid - size * .5f, mid + size * .5f}, range, w.opacity);
            }
        }
        if (w.kind == WidgetKind::Text || w.kind == WidgetKind::Button) {
            auto value = scene.ui.text.find(w.id);
            auto caption = value == scene.ui.text.end() ? w.text : value->second;
            glm::vec2 padding(8 * scale / aspect, 4 * scale);
            text(frame, {rect.min + padding, rect.max - padding}, caption, w.ink, w.textHeight * scale,
                 aspect, w.opacity);
        }
    }
    frame.canvasVertices = frame.vertices.size() - first;
}
} // namespace Dov
