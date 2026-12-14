#pragma once
#include <DovEngine/Project.hpp>
namespace Dov {
void packProject(const Project &project, const fs::path &archive);
Project unpackProject(const fs::path &archive, const fs::path &destination);
fs::path buildGame(const Project &project, const fs::path &binaries, const fs::path &destination,
                   bool windows);
} // namespace Dov
