#include <DovEngine/RHI.hpp>
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
int main() {
    Scene s;
    auto volume = s.create("Grade");
    auto &p = s.volumes[volume];
    auto ground = s.create("Ground", "Plane");
    s.at(ground).transform.scale = Vec3(12);
    s.meshes[ground].albedo = {.45, .42, .3};
    auto cube = s.create("Emissive", "Cube");
    s.at(cube).transform.position = {-.5, .5, 0};
    s.meshes[cube].strength = 3;
    s.meshes[cube].emission = {1, .12, .02};
    auto sphere = s.create("Sphere", "Sphere");
    s.at(sphere).transform.position = {.6, .5, .5};
    s.meshes[sphere].albedo = {.2, .6, 1};
    auto light = s.create("Key", "Light");
    s.at(light).transform.rotation = {-55, 20, 0};
    Camera cam;
    cam.skybox = false;
    auto r = renderer();
    auto shot = [&](float x = 0.f) {
        auto world = glm::inverse(glm::lookAt(Vec3(x, 1.8, 4), Vec3(x, .3, 0), Vec3(0, 1, 0)));
        return r->render(compose(s, cam, world, 1, false, true), 128, 128).pixels;
    };
    p.hdr = true;
    auto ref = shot();
    auto compare = [&](const char *name) {
        auto out = shot();
        unsigned count = 0;
        for (size_t i = 0; i < ref.size(); i++)
            count += std::abs(int(ref[i]) - out[i]) > 2;
        std::cout << name << " " << count << std::endl;
        check(count > 10, name);
        p = PostSettings{};
        p.hdr = true;
    };
    p.bloom = 1;
    compare("Bloom");
    p.saturation = 0;
    compare("Saturation");
    p.contrast = .5;
    compare("Contrast");
    p.grade = Vec3(1, .5, .5);
    compare("Grading");
    p.vignette = .75;
    compare("Vignette");
    p.dof = 9;
    p.focus = 1;
    compare("Defocus");
    p.ssao = 2;
    compare("Occlusion");
    p.ssr = .8;
    compare("Reflection");
    p.blur = 1;
    shot(.35);
    compare("Reprojection");
    p.ssao = 1;
    p.blur = .5;
    p.ssr = .8;
    s.post.aa = 4;
    shot();
    check(Scene::parse(s.serialize()).serialize() == s.serialize(), "Volume round trip");
    s.post.aa = 0;
    s.at(volume).active = false;
    s.post.hdr = true;
    check(shot() == ref, "Disabled volume");
    auto duplicate = s.duplicate(volume);
    check(s.volumes.contains(duplicate), "Volume duplication");
    s.erase(duplicate);
    check(!s.volumes.contains(duplicate), "Volume removal");
}
