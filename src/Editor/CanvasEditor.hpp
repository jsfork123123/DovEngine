#pragma once
#include <DovEngine/Scene.hpp>
class QWidget;
namespace Dov {
bool editCanvas(QWidget *parent,GameCanvas &canvas,const fs::path &textureFolder);
}
