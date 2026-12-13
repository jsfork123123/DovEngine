#pragma once
#include "Scene.hpp"
#include <memory>
#include <span>
namespace Dov {
struct Vertex {
    Vec3 position, color;
    glm::vec2 uv{};
    glm::uvec3 info{};
    Vec3 normal{};
    glm::vec2 surface{-1, 0};
};
struct Frame {
    Mat4 vp{1};
    Vec3 clear{};
    std::vector<Vertex> vertices;
    std::vector<uint32_t> texels{0u};
    int visible = 0, culled = 0;
};
struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;
    void resize(int w, int h) {
        if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
            throw std::runtime_error("Invalid render target size");
        width = w;
        height = h;
        pixels.resize(size_t(w) * h * 4);
    }
};
class DovRHI {
  public:
    virtual ~DovRHI() = default;
    virtual const Image &render(const Frame &, int width, int height) = 0;
    virtual std::string device() const = 0;
};
std::unique_ptr<DovRHI> openGL();
std::unique_ptr<DovRHI> vulkan(bool validation = false);
// Vulkan is the supported default. Auto is a legacy alias; OpenGL is deprecated.
std::unique_ptr<DovRHI> renderer(std::string api = "Vulkan");
Frame compose(const Scene &, const Camera &, const Mat4 &cameraTransform, float aspect, bool grid = false);
std::optional<Id> pick(const Scene &, const Mat4 &vp, glm::vec2 ndc);
} // namespace Dov
