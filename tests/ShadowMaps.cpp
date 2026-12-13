#include <DovEngine/RHI.hpp>
#include <iostream>
using namespace Dov;
static void check(bool b, const char *why) {
    if (!b)
        throw std::runtime_error(why);
}
int main() {
    Scene s;
    auto quad = s.create("Wall", "Quad"), box = s.create("Occluder", "Cube"), sun = s.create("Key", "Light");
    s.at(quad).transform.scale = Vec3(3);
    s.meshes[quad].albedo = Vec3(.7f);
    s.meshes[quad].castShadows = false;
    s.at(box).transform.position = {1.6f, 0, 2};
    s.at(box).transform.scale = Vec3(.65f);
    s.at(sun).transform.position = {4, 0, 5};
    s.at(sun).transform.rotation.y = 38.66f;
    s.ambient = Vec3(.01);
    Camera camera;
    camera.skybox = false;
    camera.orthographic = true;
    camera.orthoSize = 1;
    auto &l = s.lights[sun];
    l.shadows = true;
    l.range = 20;
    s.shadows.resolution = 512;
    s.shadows.distance = 18;
    auto r = renderer();
    auto shot = [&](float distance = 4.f) {
        auto f = compose(s, camera, glm::translate(Mat4(1), Vec3(0, 0, distance)), 1, false, true);
        check(f.culled == 1 && f.visible == 1 && !f.texels[0] && f.texels.size() < 256,
              "GPU-only offscreen caster");
        auto im = r->render(f, 96, 96);
        auto p = im.pixels[(48 * 96 + 48) * 4];
        std::cout << l.type << " " << r->counters().shadowLayers << " x " << r->counters().shadowSize << " = "
                  << int(p) << std::endl;
        return int(p);
    };
    for (int type : {0, 1, 2}) {
        l.type = type;
        l.intensity = type ? 40 : 1;
        s.meshes[box].castShadows = true;
        s.meshes[quad].receiveShadows = true;
        auto shadow = shot();
        check(r->counters().shadowLayers == (type == 1 ? 6 : type == 2 ? 1 : 3), "Layer count");
        s.meshes[box].castShadows = false;
        auto lit = shot();
        check(lit - shadow > 40, "Missing shadow");
        s.meshes[box].castShadows = true;
        s.meshes[quad].receiveShadows = false;
        check(shot() == lit, "Receiver mask");
        s.meshes[quad].receiveShadows = true;
        check(shot(20) == lit, "Shadow distance");
    }
    l.type = 0;
    l.intensity = 1;
    for (float distance : {1.f, 6.f, 14.f})
        check(shot(distance) < 45, "Cascade");
    for (int size : {1024, 2048, 4096}) {
        s.shadows.resolution = size;
        s.shadows.filter = size / 1024 - 1;
        check(shot() < 45 && r->counters().shadowSize <= unsigned(size), "Resolution");
    }
    s.shadows.resolution = 512;
    s.shadows.distance = 36;
    check(shot() < 45, "Pre-bias reference");
    s.shadows.bias = .09f;
    check(shot() > 60, "Bias");
    auto copy = Scene::parse(s.serialize());
    check(copy.shadows.bias == s.shadows.bias && !copy.meshes.at(quad).castShadows, "Saved shadow controls");
}
