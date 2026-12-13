#pragma once
#include "Core.hpp"
#include <array>
namespace Dov::Assets {
using Tri = std::array<Vec3, 3>;
struct Model {
    std::vector<Tri> triangles;
    std::vector<std::array<glm::vec2, 3>> uv;
    // Authored normals, or zero when absent/invalid (renderer uses face normal).
    std::vector<Tri> normals;
};
struct Texture {
    int width = 0, height = 0;
    std::vector<uint32_t> rgba;
    std::vector<glm::vec4> radiance;
};
uint64_t revision();
void use(const fs::path &assetsDirectory);
const Model &model(const std::string &filename);
const Texture &texture(const std::string &filename);
std::string importFile(const fs::path &src, bool image);
void material(const fs::path &file, Vec3 albedo, const std::string &image, float roughness = .68f,
              float metallic = 0);
std::pair<Vec3, std::string> material(const fs::path &file, glm::vec2 *surface = nullptr);
} // namespace Dov::Assets
