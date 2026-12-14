#pragma once
#include <DovEngine/Scene.hpp>
class QWidget;
namespace Dov {
bool editHitboxes(QWidget *parent, const Scene &scene, const Id &id, Collision &result);
}
