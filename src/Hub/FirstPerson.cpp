#include "FirstPerson.hpp"
#include <algorithm>
namespace Dov {
namespace {
const Vec3 ink{.105, .145, .20}, steel{.28, .37, .45}, orange{1, .32, .075}, ice{.12, .96, .91},
    ivory{.87, .88, .79};
Id piece(Scene &s, std::string name, Vec3 pos, Vec3 size, Vec3 tint, Id parent = {},
         std::string shape = "Cube") {
    auto id = s.create(name, shape);
    auto &o = s.at(id);
    o.parent = parent;
    o.transform = {pos, {}, size};
    auto &mesh = s.meshes[id];
    mesh.albedo = tint;
    if (tint == ice) {
        mesh.emission = ice;
        mesh.strength = 1.6f;
    }
    return id;
}
} // namespace
Id addPilot(Scene &s, Vec3 position) {
    auto first = s.objects.size();
    auto pilot = s.create("Pilot");
    s.at(pilot).transform.position = position;
    s.collisions[pilot].boxes[0].pose.scale = {.76, 1.8, .76};
    s.scripts[pilot] = {{"DovPilot.dovscript", {}}, {"DovShop.dovscript", {}}, {"DovDisplay.dovscript", {}}};
    auto camera = s.create("Visor", "Camera");
    s.at(camera).parent = pilot;
    s.at(camera).transform.position.y = .65;
    s.cameras[camera].fov = 76;
    s.cameras[camera].hour = 17.25f;
    s.scripts[camera] = {{"DovPulse.dovscript", {}}};
    auto emitter = s.create("Pulse emitter");
    s.at(emitter).parent = camera;
    s.at(emitter).transform.position = {.29, -.245, -.53};
    s.scripts[emitter] = {{"DovEmitter.dovscript", {}}};
    piece(s, "Shell", {0, 0, 0}, {.17, .145, .36}, ink, emitter);
    piece(s, "Cowl", {0, .025, -.065}, {.18, .12, .19}, ivory, emitter);
    piece(s, "Core", {0, .082, -.065}, {.055, .019, .2}, ice, emitter);
    piece(s, "Status", {0, .015, .182}, {.12, .03, .008}, ice, emitter);
    for (float x : {-.095f, .095f})
        piece(s, "Fin", {x, .01, -.035}, {.022, .085, .27}, orange, emitter);
    for (int i = 0; i < 4; ++i)
        piece(s, "Ridge", {0, .076, .045f + i * .035f}, {.155, .012, .012}, steel, emitter);
    for (size_t i = first; i < s.objects.size(); ++i)
        if (s.meshes.contains(s.objects[i].id))
            s.meshes.at(s.objects[i].id).castShadows = false;
    std::rotate(s.objects.begin(), s.objects.begin() + first, s.objects.end());
    return pilot;
}
Id addDrone(Scene &s, Vec3 position) {
    auto id = piece(s, "Sentinel", position, {1.45, .95, 1.15}, orange);
    s.collisions[id] = {};
    s.scripts[id] = {{"DovDrone.dovscript", {}}};
    piece(s, "Visor", {0, .03, .49}, {.85, .56, .14}, ink, id);
    piece(s, "Optic", {0, .04, .58}, {.54, .18, .06}, ice, id);
    for (float x : {-.65f, .65f}) {
        piece(s, "Rotor", {x, 0, 0}, {.37, .52, .86}, ink, id, "Cylinder");
        piece(s, "Glow", {x, -.25, 0}, {.29, .19, .68}, ice, id, "Cylinder");
    }
    return id;
}
Scene firstPersonScene() {
    Scene s;
    auto pilot = addPilot(s, {0, .91, 31});
    s.bodies[pilot].mode = BodyMode::Character;
    s.motion[pilot] = {};
    for (auto p : {Vec3(0, 1.56, 18), Vec3(20, 1.56, 24), Vec3(-24, 1.56, 17), Vec3(14, 1.56, 1),
                   Vec3(-9, 1.56, -8), Vec3(-28, 1.56, -22), Vec3(0, 1.56, -31), Vec3(28, 1.56, -23),
                   Vec3(30, 1.56, 7), Vec3(-32, 1.56, 1)})
        addDrone(s, p);
    auto sun = s.create("Dusk", "Light");
    s.at(sun).transform.rotation = {-48, -32, 0};
    s.lights[sun].intensity = 2.6;
    s.lights[sun].shadows = true;
    s.shadows.distance = 48;
    s.shadows.bias = .0018f;
    s.shadows.normalBias = .045f;
    s.post.vignette = .26;
    s.post.contrast = 1.08;
    s.lights[sun].color = {1, .84, .68};
    s.ambient = {.18, .24, .38};
    s.air.fog = .003;
    s.air.haze = 1.6;
    auto solid = [&](std::string name, Vec3 pos, Vec3 size, Vec3 color) {
        auto id = piece(s, name, pos, size, color);
        s.collisions[id] = {};
        return id;
    };
    solid("Dry dock", {0, -.5, 0}, {80, 1, 80}, {.33, .38, .42});
    for (float sign : {-1.f, 1.f}) {
        solid("Sea wall", {sign * 40, 3, 0}, {1, 6, 81}, steel);
        solid("Blast wall", {0, 3, sign * 40}, {80, 6, 1}, steel);
        for (float k : {-32.f, -16.f, 0.f, 16.f, 32.f}) {
            float h = 12 + 8 * std::abs(std::sin(k * 1.1f + sign));
            piece(s, "Refinery", {sign * 47, h / 2, k}, {10, h, 12}, ink);
            piece(s, "Stack", {k, h * .5f, sign * 48}, {9, h, 9}, steel, {}, "Cylinder");
            piece(s, "Beacon", {k, h, sign * 48}, {9.2, .6, 9.2}, orange, {}, "Cylinder");
            piece(s, "Rib", {sign * 39.6f, 3, k}, {.3, 6, 2}, orange);
            piece(s, "Pier", {k, 3, sign * 39.6f}, {2, 6, .3}, orange);
        }
        for (float z : {-22.f, 22.f}) {
            solid("Generator", {sign * 8, 1.3, z}, {3, 2.6, 4}, ink);
            for (float y : {.4f, 1.f, 1.6f, 2.2f})
                piece(s, "Vent", {sign * 8, y, z}, {3.1, .19, 4.1}, y == 2.2f ? ice : steel);
        }
        for (float z : {-32.f, 32.f}) {
            for (int i = 0; i < 9; ++i) {
                auto stripe = piece(s, "Hazard", {sign * (4.4f + i * .65f), .022, z}, {.3, .018, 2}, orange);
                s.at(stripe).transform.rotation.y = 27 * sign;
            }
        }
        for (float x : {3.6f, 19.f}) {
            piece(s, "Lane", {x * sign, .012, 0}, {.13, .02, 78}, ivory);
            piece(s, "Lane", {0, .013, x * sign}, {78, .02, .13}, ivory);
        }
        for (float x : {-6.f, 6.f}) {
            solid("Gate", {x, 3, sign * 14}, {1.4, 6, 2}, ink);
            piece(s, "Strip", {x, 3, sign * 14 + 1.01f}, {.32, 5, .05}, ice);
        }
        for (int i = -4; i <= 4; ++i) {
            auto brace = piece(s, "Chevron", {i * 1.35f, 6, sign * 14 + 1.01f}, {.4, 1.28, .07}, ink);
            s.at(brace).transform.rotation.z = i < 0 ? -28 : 28;
        }
        piece(s, "Gantry", {0, 6, sign * 14}, {14, 1.3, 2}, orange);
        piece(s, "Signal", {0, 5.3f, sign * 14}, {9, .14, 1}, ice);
    }
    solid("Reactor", {0, 3, 0}, {7, 6, 7}, ink);
    for (float y : {1.f, 4.8f, 6.1f})
        piece(s, "Ring", {0, y, 0}, {7.08, .24, 7.08}, ice);
    piece(s, "Spire", {0, 10, 0}, {4.2, 9, 4.2}, steel, {}, "Cylinder");
    piece(s, "Antenna", {0, 16, 0}, {.22, 5, .22}, ice);
    for (float x : {-26.f, -12.f, 12.f, 26.f})
        for (float z : {-28.f, -12.f, 11.f, 27.f}) {
            float shift = std::sin(x + z) * 3;
            Vec3 center{x, 1.6, z + shift};
            Vec3 dim = std::abs(x) < 20 ? Vec3(7, 3.2, 3.5) : Vec3(4, 3.2, 8);
            solid("Cargo", center, dim, x * z > 0 ? orange : steel);
            for (float k : {-.42f, .42f})
                piece(s, "Strap", center + Vec3(dim.x * k, 0, 0), {.25, 3.28, dim.z + .08}, ink);
            piece(s, "ID", center + Vec3(0, .5f, dim.z * .5f + .02f), {1.8, .45, .05}, ivory);
        }
    for (int i = -3; i <= 3; ++i) {
        piece(s, "Deck seam", {0, .004, i * 10.f}, {79, .005, .06}, ink);
        piece(s, "Deck seam", {i * 10.f, .004, 0}, {.06, .005, 79}, ink);
    }
    for (int i = -7; i <= 7; i++)
        piece(s, "Mark", {0, .015f, 5.f * i}, {.21, .025, 1.8}, orange);
    return s;
}
} // namespace Dov
