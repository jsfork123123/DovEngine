#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <iostream>
using namespace Dov;
static void check(bool b, const char *name) {
    if (!b)
        throw std::runtime_error(name);
}
int main() {
    auto dir = fs::temp_directory_path() / uuid();
    Assets::use(dir);
    std::string hdr = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n";
    for (int i = 0; i < 2; i++)
        hdr += std::string({char(128), char(64), char(32), char(131)});
    write(dir / "Textures" / "probe.hdr", hdr);
    auto &probe = Assets::texture("probe.hdr");
    check(probe.radiance.at(0).x == 4, "Radiance decode");
    auto r = renderer();
    Scene s;
    Camera cam;
    cam.hour = 12;
    auto shot = [&] {
        Mat4 view = glm::translate(Mat4(1), Vec3(0, 0, 3));
        return r->render(compose(s, cam, view, 1, false, true), 128, 128).pixels;
    };
    auto center = [](auto &pixels) { return int(pixels[(64 * 128 + 64) * 4]); };
    auto changed = [](auto &a, auto b) {
        int count = 0;
        for (size_t i = 0; i < a.size(); i++)
            count += (std::abs(int(a[i]) - b[i]) > 4);
        std::cout << count << " channels changed" << std::endl;
        return count > 50;
    };
    auto sky = shot();
    s.air.wind = .5;
    s.tick(.5);
    check(changed(sky, shot()), "Wind");
    auto shifted = shot();
    s.air.haze = 4;
    check(changed(shifted, shot()), "Air mass");
    s.environment = "probe.hdr";
    s.post = {true, false, -3};
    auto im = shot();
    std::cout << "Probe red " << center(im) << std::endl;
    if (r->counters().hdr)
        check(center(im) > 180 && center(im) < 195, "HDR sky");
    s.environment.clear();
    s.post = {};
    auto quad = s.create("Receiver", "Quad");
    s.at(quad).transform.scale = Vec3(4);
    s.meshes[quad].albedo = Vec3(.65);
    s.air.sync = true;
    auto day = shot();
    cam.hour = 0;
    auto night = shot();
    check(center(day) > center(night) + 30, "Daylight sync");
    cam.hour = 12;
    s.air.fog = .45;
    check(changed(day, shot()), "Distance fog");
    s.air.fog = 0;
    s.air.height = .5;
    s.air.falloff = 2;
    auto height = shot();
    check(changed(day, height), "Height fog");
    check(height[(100 * 128 + 64) * 4] > height[(28 * 128 + 64) * 4], "Fog falloff");
    check(Scene::parse(s.serialize()).serialize() == s.serialize(), "Atmosphere round trip");
    fs::remove_all(dir);
}
