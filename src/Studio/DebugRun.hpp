#pragma once
#include <DovEngine/Project.hpp>
#include <DovEngine/Script.hpp>
#include <QJsonObject>
namespace Dov {
QJsonObject debugRun(const Project &project, const Script::SourceOverrides &overrides);
void verifyDebugRun(const Project &project);
} // namespace Dov
