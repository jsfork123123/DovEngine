#pragma once
#include "Graphics.hpp"
#include <memory>
#include <span>
struct SDL_Window;
namespace Dov {
struct Vertex {
    Vec3 position, color;
    glm::vec2 uv{};
    glm::uvec3 info{};
    Vec3 normal{};
    glm::vec2 surface{-1, 0};
};
struct IndexedMesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
struct Instance {
    Mat4 model{1};
    Vec3 color{1};
    glm::uvec3 info{};
    glm::vec2 surface{-10, 0}; // -10 selects the per-vertex stream (grid, sky, diagnostics).
    glm::vec4 uvTransform{1, 1, 0, 0}, glow{0}, options{1, .5, 1, 0};
};
struct TextureKey {
    std::string file;
    Sampling sampling;
    bool srgb = true;
    auto operator<=>(const TextureKey &) const = default;
};
using MaterialTextures = std::array<TextureKey, 7>;
struct Batch {
    std::shared_ptr<const IndexedMesh> mesh;
    std::vector<Instance> instances;
    MaterialTextures textures;
    bool transparent = false;
    float depth = 0;
};
struct Surface {
    SDL_Window *window{};
    uintptr_t native{};
    void *connection{};
};
struct RenderStats {
    double gpuMs=-1;
    uint64_t localBytes=0;
    uint32_t renderWidth=0,renderHeight=0;
    bool vsync=true;
    bool hdr{};
    int aa{};
    uint32_t shadowSize{}, shadowLayers{};
    uint64_t imageUploads{}, compressedUploads{};
    uint32_t mipLevels{}, textureSize{};
    float anisotropy{};
    uint64_t frames{}, uploads{}, uploadedBytes{}, readbacks{}, rebuilds{}, drawCalls{};
};
struct Frame {
    float scale=1;
    bool vsync=true;
    MaterialTextures background{};
    PostSettings post;
    glm::vec4 projection{}; // Near, far, horizontal and vertical view scale.
    bool ortho=false;
    std::vector<Batch> batches, casters;
    uint32_t shadowSize=1024;
    std::vector<Mat4> shadowViews;
    size_t triangles() const {
        size_t n = vertices.size();
        for (auto &batch : batches)
            n += batch.mesh->indices.size() * batch.instances.size();
        return n / 3;
    }
    Mat4 vp{1};
    Vec3 clear{};
    std::vector<Vertex> vertices;
    size_t canvasVertices = 0; // Canvas quads are the suffix of vertices.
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
    virtual bool presenting() const { return false; }
    virtual bool indexed() const { return false; }
    virtual RenderStats counters() const { return {}; }
    virtual void present(const Frame &, int, int) { throw std::logic_error("No presentation surface"); }
    virtual std::string device() const = 0;
};
std::unique_ptr<DovRHI> openGL();
std::unique_ptr<DovRHI> vulkan(bool validation = false, Surface surface = {});
// Vulkan is the supported default. Auto is a legacy alias; OpenGL is deprecated.
std::unique_ptr<DovRHI> renderer(std::string api = "Vulkan", Surface surface = {});
Frame compose(const Scene &, const Camera &, const Mat4 &cameraTransform, float aspect, bool grid = false,
              bool indexed = false,const Graphics &graphics={},int debug=0,bool gameUi=true);
std::optional<Id> pick(const Scene &, const Mat4 &vp, glm::vec2 ndc, std::optional<Vec3> eye = {});
} // namespace Dov
