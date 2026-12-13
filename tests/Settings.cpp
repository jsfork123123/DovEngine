#include <algorithm>
#include <DovEngine/RHI.hpp>
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
int main() {
    auto dir = fs::temp_directory_path() / uuid();
    check(!Graphics::load(dir).overrideScene, "Missing file should preserve settings");
    Scene s;
    auto id = s.create("Object", "Cube"), sun = s.create("Sun", "Light");
    s.lights[sun].shadows = true;
    s.meshes[id].albedo = {.8, .4, .2};
    Camera cam;
    cam.skybox = false;
    Mat4 world = glm::translate(Mat4(1), Vec3(0, 0, 3));
    auto r = renderer();
    for (int i = 0; i < 5; i++) {
        auto g = Graphics::quality(i);
        if (i == 4) {
            g.scale = 1.5;
            g.fps = 144;
            g.aa = 1;
            g.overrideScene = true;
            g.vsync = false;
        }
        g.save(dir);
        auto loaded = Graphics::load(dir);
        check(g.aa == loaded.aa && g.scale == loaded.scale && g.preset == loaded.preset &&
                  g.fps == loaded.fps && g.vsync == loaded.vsync,
              "Settings round trip");
        auto f = compose(s, cam, world, 1, false, true, loaded);
        check(f.post.aa == g.aa && f.shadowSize == g.shadowSize && f.scale == g.scale, "Preset not applied");
        auto &im = r->render(f, 96, 96);
        auto c = r->counters();
        check(c.localBytes && c.renderWidth == 96 * g.scale && im.width == 96, "Render scale");
        std::cout << c.renderWidth << "px " << c.aa << " AA " << c.gpuMs << " GPU ms " << c.localBytes
                  << " bytes" << std::endl;
    }
    auto image = [&](int debug) {
        return r->render(compose(s, cam, world, 1, false, true, {}, debug), 96, 96).pixels;
    };
    auto lit = image(0), unlit = image(1), normal = image(2), shadow = image(3);
    check(lit != unlit && unlit != normal && shadow != normal, "Debug output");
    check(normal[(48 * 96 + 48) * 4 + 2] > 250, "Normal visualization");
    check(shadow[0] == 255 && *std::min_element(shadow.begin(), shadow.end()) < 250, "Depth image");
    write(dir / "Graphics.json", "{");
    check(!Graphics::load(dir).overrideScene, "Corrupt settings fallback");
    fs::remove_all(dir);
}
