#pragma once
#include "Core.hpp"

namespace Dov::AssetIdentity {
fs::path resolve(const fs::path &directory, std::string_view reference);
std::string reference(const fs::path &directory, const fs::path &file);
void move(const fs::path &directory, const fs::path &from, const fs::path &to);
fs::path sidecar(fs::path file);
void invalidate();
} // namespace Dov::AssetIdentity
