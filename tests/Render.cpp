#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <SDL3/SDL.h>
#include <iostream>
using namespace Dov;
int main(int argc, char **argv) {
    try {
        if (!SDL_Init(SDL_INIT_VIDEO))
            throw std::runtime_error(SDL_GetError());
        // Exercise the production backend selector, including the legacy Auto alias.
        const std::string api = argc > 1 ? argv[1] : "vk";
        auto r = api == "gl" ? renderer("OpenGL") : api == "auto" ? renderer("Auto") : renderer();
        auto s = Scene::demo();
        auto c = *s.camera();
        s.cameras.at(c).skybox = false;
        for (int w : {256, 512, 512}) {
            auto f = compose(s, s.cameras.at(c), s.world(c), float(w) / 200);
            if (f.visible != 2 || f.vertices.size() != 39)
                throw std::runtime_error("geometry");
            auto &im = r->render(f, w, 200);
            int cyan = 0, orange = 0;
            for (size_t i = 0; i < im.pixels.size(); i += 4) {
                auto p = im.pixels.data() + i;
                if (p[0] > 225 && p[2] < 85)
                    ++orange;
                if (p[2] > 100 && p[0] < 65)
                    ++cyan;
            }
            std::cout << w << " x 200: orange=" << orange << ", cyan=" << cyan << std::endl;
            if (orange < 100 || cyan < 100)
                throw std::runtime_error("Missing primitive");
        }
        s.at(c).transform.rotation.y = 180;
        auto back = compose(s, s.cameras.at(c), s.world(c), 1);
        if (back.visible != 0 || back.culled != 2)
            throw std::runtime_error("culling");
        r->render(back, 128, 128);
        {
            Scene stage;
            auto receiver = stage.create("Receiver", "Quad");
            auto caster = stage.create("Off-camera caster", "Cube");
            auto sun = stage.create("Sun", "Light");
            stage.at(caster).transform.position = {3, 0, 3};
            stage.at(sun).transform.rotation.y = 45;
            stage.lights.at(sun).shadows = true;
            Camera cam;
            cam.orthographic = true;
            cam.orthoSize = 1;
            cam.skybox = false;
            auto view = glm::translate(Mat4(1), Vec3(0, 0, 5));
            auto withCaster = compose(stage, cam, view, 1);
            stage.at(caster).active = false;
            auto withoutCaster = compose(stage, cam, view, 1);
            if (withCaster.visible != 1 || withCaster.culled != 1 ||
                withCaster.vertices.size() != withoutCaster.vertices.size() ||
                withCaster.texels[0] == 0 || withCaster.texels == withoutCaster.texels)
                throw std::runtime_error("Camera-culled caster did not contribute to shadow map");
            std::cout << "Off-camera shadow caster OK\n";
        }
        if (argc >= 3) {
            auto root = fs::temp_directory_path() / uuid(), src = fs::path(argv[2]);
            Assets::use(root);
            Scene tex;
            auto id = tex.create("Peak", "model:" + Assets::importFile(src / "peak.obj", false));
            tex.meshes.at(id).texture = Assets::importFile(src / "stripes.ppm", true);
            tex.meshes.at(id).albedo = Vec3(1);
            auto view = glm::translate(Mat4(1), Vec3(0, 0, 2));
            auto frame = compose(tex, Camera{}, view, 1);
            if (pick(tex, frame.vp, {0, 0}) != id)
                throw std::runtime_error("Model picking failed");
            auto &image = r->render(frame, 128, 128);
            auto pixel = [&](int x, int c) { return image.pixels.at((70 * 128 + x) * 4 + c); };
            std::cout << "Lit red/green samples: " << int(pixel(57, 0)) << "/" << int(pixel(57, 1)) << " and "
                      << int(pixel(71, 0)) << "/" << int(pixel(71, 1)) << std::endl;
            // Dielectrics have a nonzero achromatic specular lobe even on a pure red or green albedo.
            if (int(pixel(57, 0)) - pixel(57, 1) < 80 || int(pixel(71, 1)) - pixel(71, 0) < 80)
                throw std::runtime_error("Lit texture sampling failed");
            for (auto &v : frame.vertices)
                v.surface.x = -1;
            r->render(frame, 128, 128);
            if (pixel(57, 0) != 255 || pixel(57, 1) != 0 || pixel(71, 1) != 255 || pixel(71, 0) != 0)
                throw std::runtime_error("Unlit texel mismatch");
            fs::remove_all(root);
            std::cout << "Textured OBJ and picking OK\n";
        }
        {
            auto stage = Scene::demo();
            auto camera = *stage.camera();
            auto &cam = stage.cameras.at(camera);
            cam.skybox = false;
            auto plane = stage.create("Floor", "Plane");
            stage.at(plane).transform.scale = {9, 1, 9};
            auto shot = [&]() {
                auto f = compose(stage, cam, stage.world(camera), 1.6f);
                return r->render(f, 320, 200).pixels;
            };
            auto initial = shot();
            stage.lights.begin()->second.shadows = true;
            auto shadow = shot();
            auto diff = [](auto &a, auto &b) {
                int count = 0;
                for (size_t i = 0; i < a.size(); i += 4)
                    if (std::abs(int(a[i + 1]) - int(b[i + 1])) > 10)
                        count++;
                return count;
            };
            stage.meshes.at(plane).metallic = 1;
            auto metal = shot();
            cam.skybox = true;
            auto sky = shot();
            cam.hour = 19;
            auto sunset = shot();
            cam.hour = 1;
            auto night = shot();
            cam.hour = 14;
            cam.clouds = 0;
            auto clear = shot();
            std::cout << "Different green pixels: shadows " << diff(initial, shadow) << ", metal "
                      << diff(shadow, metal) << ", sky " << diff(metal, sky) << std::endl;
            if (diff(initial, shadow) < 10 || diff(shadow, metal) < 100 || diff(metal, sky) < 100)
                throw std::runtime_error("Lighting pass failed");
            if (diff(sky, sunset) < 800 || diff(sunset, night) < 800 || diff(sky, clear) < 50)
                throw std::runtime_error("Sky daylight, sunset, night or cloud control failed");
        }
        r.reset();
        SDL_Quit();
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << std::endl;
        SDL_Quit();
        return 1;
    }
}
