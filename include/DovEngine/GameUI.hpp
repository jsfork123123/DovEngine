#pragma once
#include "Scene.hpp"
namespace Dov::GameUI {
enum class Pointer { Move, Press, Release, Cancel };
struct Rect {
    glm::vec2 min, max;
    bool contains(glm::vec2 p) const;
};
float scale(const GameCanvas &canvas, float aspect);
Rect bounds(const GameCanvas &canvas, const GameWidget &widget, float aspect);
bool visible(const Scene &scene, const GameWidget &widget);
bool modal(const Scene &scene);
bool pointer(Scene &scene, Pointer event, glm::vec2 normalized, float aspect);
bool keyboard(Scene &scene, bool activate, bool reverse = false);
} // namespace Dov::GameUI
