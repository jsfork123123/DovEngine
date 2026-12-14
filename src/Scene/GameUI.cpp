#include <DovEngine/GameUI.hpp>
#include <algorithm>
#include <cmath>

namespace Dov::GameUI {
bool Rect::contains(glm::vec2 p) const {
    return p.x >= min.x && p.x < max.x && p.y >= min.y && p.y < max.y;
}
float scale(const GameCanvas &canvas, float aspect) {
    auto reference = aspect < 1 && canvas.portraitReference.x > 0 && canvas.portraitReference.y > 0
                         ? canvas.portraitReference
                         : canvas.reference;
    return std::min(aspect / reference.x, 1.f / reference.y);
}
Rect bounds(const GameCanvas &canvas, const GameWidget &widget, float aspect) {
    glm::vec2 screen(aspect, 1.f);
    auto factor = scale(canvas, aspect);
    auto size = widget.size * factor / screen;
    auto min = widget.anchor + widget.offset * factor / screen - widget.anchor * size;
    return {min, min + size};
}
bool visible(const Scene &scene, const GameWidget &widget) {
    auto group = scene.ui.groups.find(widget.group);
    return widget.enabled && widget.opacity > 0 && (group == scene.ui.groups.end() || group->second);
}
bool modal(const Scene &scene) {
    return !scene.canvas.modalGroup.empty() && std::ranges::any_of(scene.canvas.widgets, [&](auto &w) {
        return w.group == scene.canvas.modalGroup && visible(scene, w);
    });
}
static bool active(const Scene &scene, const GameWidget &w, bool blocks) {
    return w.kind == WidgetKind::Button && visible(scene, w) &&
           (!blocks || w.group == scene.canvas.modalGroup);
}
bool pointer(Scene &scene, Pointer event, glm::vec2 p, float aspect) {
    auto &ui = scene.ui;
    if (event == Pointer::Cancel || !(aspect > 0 && std::isfinite(aspect))) {
        ui.hovered.clear();
        ui.pressed.clear();
        ui.focused.clear();
        return false;
    }
    bool blocks = modal(scene);
    ui.hovered.clear();
    if (Rect{{0, 0}, {1, 1}}.contains(p))
        for (auto it = scene.canvas.widgets.rbegin(); it != scene.canvas.widgets.rend(); ++it)
            if (active(scene, *it, blocks) && bounds(scene.canvas, *it, aspect).contains(p)) {
                ui.hovered = it->id;
                break;
            }
    bool consumed = blocks || !ui.pressed.empty() || !ui.hovered.empty();
    if (event == Pointer::Press) {
        ui.pressed = ui.hovered;
        ui.focused = ui.hovered;
    } else if (event == Pointer::Release) {
        if (!ui.pressed.empty() && ui.pressed == ui.hovered)
            ui.clicks.insert(ui.pressed);
        ui.pressed.clear();
    }
    return consumed;
}
bool keyboard(Scene &scene, bool activate, bool reverse) {
    const bool blocks = modal(scene);
    if (!blocks)
        return false;
    std::vector<std::string_view> buttons;
    for (auto &w : scene.canvas.widgets)
        if (active(scene, w, blocks))
            buttons.push_back(w.id);
    if (buttons.empty())
        return true;
    auto &selected = scene.ui.focused;
    auto found = std::ranges::find(buttons, selected);
    if (activate) {
        if (found != buttons.end())
            scene.ui.clicks.insert(selected);
    } else if (found == buttons.end())
        selected = reverse ? buttons.back() : buttons.front();
    else {
        auto index = size_t(found - buttons.begin());
        selected = buttons[(index + buttons.size() + (reverse ? buttons.size() - 1 : 1)) % buttons.size()];
    }
    return true;
}
} // namespace Dov::GameUI
