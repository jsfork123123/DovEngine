#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <SDL3/SDL.h>
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
int main(int argc, char **) {
    auto dir = fs::temp_directory_path() / uuid();
    Assets::use(dir);
    auto color = [&](std::string name, int r, int g, int b) {
        write(dir / "Textures" / name, std::string("P6\n1 1\n255\n") + char(r) + char(g) + char(b));
    };
    color("tilt.ppm", 255, 128, 128);
    color("grey.ppm", 50, 50, 50);
    color("red.ppm", 255, 0, 0);
    color("black.ppm", 0, 0, 0);
    auto file = dir / "test.dovmat";
    Assets::material(file, Vec3(1), "grey.ppm");
    check(loadMaterialFile(file).texture == "grey.ppm", "Legacy material");
    Scene s;
    auto id = s.create("Object", "Quad");
    auto &mesh = s.meshes[id];
    mesh.albedo = Vec3(.6f);
    mesh.metallic = .6f;
    mesh.roughness = .7f;
    auto sun = s.create("Light", "Light");
    s.at(sun).transform.rotation = {0, 20, 0};
    Camera cam;
    cam.skybox = false;
    cam.background = Vec3(0);
    auto view = glm::translate(Mat4(1), Vec3(0, 0, 2));
    bool wsi = argc > 1;
    if (wsi)
        check(SDL_Init(SDL_INIT_VIDEO), "SDL");
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> win(
        wsi ? SDL_CreateWindow("Preview", 240, 240, SDL_WINDOW_VULKAN) : nullptr, SDL_DestroyWindow);
    if (wsi)
        check(bool(win), "Window");
    auto r = renderer("Vulkan", {win.get()});
    auto shot = [&] {
        auto f = compose(s, cam, view, 1, false, true);
        if (wsi)
            r->present(f, 240, 240);
        auto &im = r->render(f, 96, 96);
        auto p = &im.pixels[(48 * 96 + 48) * 4];
        return Vec3(p[0], p[1], p[2]);
    };
    auto base = shot();
    check(base.r > 30, "Unlit reference");
    for (int i = 0; i < 5; i++) {
        mesh.maps[i] = i == 0 ? "tilt.ppm" : i == 4 ? "red.ppm" : "grey.ppm";
        mesh.strength = i == 4 ? .55f : 0;
        auto out = shot();
        std::cout << "Map " << i << " change " << glm::length(out - base) << std::endl;
        check(glm::length(out - base) > 3, "Missing PBR map");
        mesh.maps[i].clear();
    }
    mesh.strength = 0;
    std::string tga(18, 0);
    tga[2] = 2;
    tga[12] = 2;
    tga[14] = 1;
    tga[16] = 32;
    tga[17] = 40;
    tga.append(4, char(255));
    tga.append(4, char(64));
    write(dir / "Textures" / "mask.tga", tga);
    mesh.texture = "mask.tga";
    mesh.sampling.filter = 0;
    mesh.offset.x = .25f;
    check(shot().r == 0, "Alpha clip");
    mesh.offset.x = -.25f;
    check(shot().r > 30, "UV offset");
    mesh.offset.x = 0;
    mesh.texture.clear();
    mesh.opacity = .5f;
    check(glm::length(shot() - base * .5f) < 4, "Transparency");
    mesh.opacity = 1;
    mesh.doubleSided = false;
    check(shot().r > 30, "Front face discarded");
    s.at(id).transform.rotation.y = 180;
    check(shot().r == 0, "Back face visible");
    mesh.doubleSided = true;
    check(shot().r > 30, "Back face hidden");
    mesh.maps[0] = "tilt.ppm";
    mesh.maps[4] = "red.ppm";
    mesh.strength = 1;
    mesh.offset = {1, -1};
    mesh.tiling = {2, 2};
    mesh.blend = true;
    mesh.cutoff = .02;
    saveMaterialFile(file, mesh);
    auto ref = s.serialize();
    mesh = loadMaterialFile(file);
    mesh.shape = "Quad";
    check(ref == s.serialize() && ref == Scene::parse(ref).serialize(), "Material serialization");
    if (wsi)
        check(r->counters().rebuilds > 0, "No presentation");
    mesh = Mesh{};
    mesh.shape = "Quad";
    mesh.albedo = Vec3(0);
    mesh.strength = 4;
    s.lights[sun].intensity = 0;
    check(shot().r == 255, "LDR clip");
    s.post = {true, false, -3};
    auto bright = shot();
    auto fp = r->counters().hdr;
    mesh.strength = 2;
    auto dim = shot();
    std::cout << "Exposure test " << bright.r << " and " << dim.r << std::endl;
    if (fp)
        check(bright.r > 180 && bright.r < 195 && dim.r > 130 && dim.r < 145, "FP16 highlight retention");
    s.post.aces = true;
    check(shot().r > dim.r + 8, "Tone mapping");
    s.post.exposure = -1;
    check(shot().r > bright.r, "Exposure");
    auto post = Scene::parse(s.serialize()).post;
    check(post.hdr && post.aces && post.exposure == -1, "HDR round trip");
    s.post.hdr = false;
    check(shot().r == 255 && !r->counters().hdr, "Direct output");
    s.at(id).transform.rotation = {0, 0, 26};
    mesh.strength = 1;
    for (int aa : {0, 1, 2, 4, 8, 0}) {
        s.post.aa = aa;
        auto frame = compose(s, cam, view, 1, false, true);
        if (wsi)
            r->present(frame, 240, 240);
        auto &im = r->render(frame, 96, 96);
        auto actual = r->counters().aa;
        int edges = 0;
        for (size_t i = 0; i < im.pixels.size(); i += 4)
            if (im.pixels[i] > 4 && im.pixels[i] < 250)
                ++edges;
        std::cout << "Requested AA " << aa << ", active " << actual << ", coverage pixels " << edges
                  << std::endl;
        check(aa ? actual > 0 && actual <= aa && edges > 20 : actual == 0 && edges == 0, "Anti-aliasing");
        check(Scene::parse(s.serialize()).post.aa == aa, "AA round trip");
    }
    r.reset();
    win.reset();
    if (wsi)
        SDL_Quit();
    fs::remove_all(dir);
}
