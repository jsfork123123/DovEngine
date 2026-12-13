#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include "../src/Renderer/MipChain.hpp"
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    auto dir = fs::temp_directory_path() / uuid();
    Assets::use(dir);
    auto file = Assets::importFile(fs::path(argv[1]) / "stripes.ppm", true);
    auto mip = Mip::reduce(Assets::texture(file), true);
    check(mip.width == 1 && (mip.rgba.at(0) & 255) == 188, "sRGB mip");
    auto r = renderer();
    Scene s;
    auto id = s.create("stripes", "Sprite");
    auto &mesh = s.meshes[id];
    mesh.texture = file;
    mesh.albedo = Vec3(1);
    Camera camera;
    camera.skybox = false;
    camera.orthographic = true;
    camera.orthoSize = .51f;
    Mat4 world = glm::translate(Mat4(1), Vec3(0, 0, 2));
    auto render = [&](float shift = 0) {
        auto f = compose(s, camera, world, 1, false, true);
        check(f.texels.size() == 10, "Texture copied to storage buffer");
        if (shift != 0) {
            auto uv = std::make_shared<IndexedMesh>(*f.batches.front().mesh);
            for (auto &v : uv->vertices)
                v.uv.x += shift;
            f.batches.front().mesh = uv;
        }
        return r->render(f, 128, 128).pixels;
    };
    auto red = [](auto &image, int x) { return image[(64 * 128 + x) * 4]; };
    auto &opt = mesh.sampling;
    opt.filter = 0;
    auto sharp = render();
    check(red(sharp, 63) > 250 && red(sharp, 64) < 5, "Nearest sampling");
    render();
    check(r->counters().imageUploads == 1 && r->counters().mipLevels == 2, "Cache or mipmap");
    auto clamped = render(1);
    opt.wrap = 1;
    auto repeated = render(1);
    opt.wrap = 2;
    auto mirrored = render(1);
    check(red(clamped, 20) < 5 && red(repeated, 20) > 250 && red(mirrored, 20) < 5 &&
              red(mirrored, 100) > 250,
          "Wrap modes");
    opt.filter = 1;
    auto smooth = render();
    check(red(smooth, 63) > 170 && red(smooth, 63) < 205, "Bilinear");
    opt.filter = 2;
    opt.compress = true;
    opt.anisotropy = 16;
    auto tri = render();
    auto stats = r->counters();
    check(red(tri, 25) > 180 && red(tri, 99) < 70 && stats.anisotropy >= 1 && stats.anisotropy <= 16,
          "Trilinear / BC1 fallback");
    opt.maxSize = 1;
    opt.compress = false;
    auto small = render();
    check(r->counters().textureSize == 1 && std::abs(int(red(small, 20)) - 188) < 4, "Resolution limit");
    check(Scene::parse(s.serialize()).meshes.at(id).sampling == opt, "Sampler roundtrip");
    std::cout << "Sampler tests passed. BC1 uploads " << stats.compressedUploads << ", anisotropy "
              << stats.anisotropy << "\n";
    fs::remove_all(dir);
}
