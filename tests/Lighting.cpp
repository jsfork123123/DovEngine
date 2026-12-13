#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
int main() {
    auto dir = fs::temp_directory_path() / uuid();
    Assets::use(dir);
    write(dir / "Textures" / "blue.ppm", std::string("P6\n1 1\n255\n") + char(0) + char(0) + char(255));
    Scene s;
    auto quad = s.create("Object", "Quad");
    auto &mesh = s.meshes[quad];
    mesh.albedo = Vec3(.5f);
    mesh.roughness = .8f;
    s.ambient = Vec3(0);
    auto a = s.create("Sun", "Light"), b = s.create("Fill", "Light");
    s.lights[a].color = {1, 0, 0};
    auto &l = s.lights[b];
    l.color = {0, 1, 0};
    Camera cam;
    cam.skybox = false;
    auto r = renderer();
    auto shot = [&] {
        auto f = compose(s, cam, glm::translate(Mat4(1), Vec3(0, 0, 2)), 1, false, true);
        auto &im = r->render(f, 96, 96);
        auto p = &im.pixels[(48 * 96 + 48) * 4];
        std::cout << int(p[0]) << " " << int(p[1]) << " " << int(p[2]) << std::endl;
        return Vec3(p[0], p[1], p[2]);
    };
    auto both = shot();
    check(both.r > 50 && both.g > 50 && both.b == 0, "Two directional lights");
    l.type = 1;
    auto &t = s.at(b).transform;
    t.position.z = 1;
    auto close = shot();
    t.position.z = 3;
    check(shot().g < close.g * .6f, "Point attenuation");
    l.range = 2;
    check(shot().g == 0, "Range");
    l.type = 2;
    t.position.z = 1;
    check(shot().g > 50, "Spot center");
    t.rotation.y = 60;
    check(shot().g == 0, "Spot cone");
    s.ambient = {0, 0, .2f};
    check(shot().b > 25, "Ambient");
    s.ambient = Vec3(0);
    s.environment = "blue.ppm";
    mesh.metallic = 1;
    check(shot().b > 65, "Specular IBL");
    mesh.metallic = 0;
    check(shot().b > 65, "Diffuse IBL");
    auto copy = Scene::parse(s.serialize());
    check(copy.lights.at(b).type == 2 && copy.lights.at(b).range == 2 && copy.environment == s.environment,
          "Lighting roundtrip");
    fs::remove_all(dir);
}
