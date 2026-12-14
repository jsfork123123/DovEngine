#pragma once
#include <DovEngine/Scene.hpp>
namespace Dov {
Scene firstPersonScene();
void installGameplay(const fs::path &directory);
Id addPilot(Scene &s, Vec3 position);
Id addDrone(Scene &s, Vec3 position);
} // namespace Dov
