#include <DovEngine/Project.hpp>
#include <DovEngine/Physics.hpp>
#include <DovEngine/RHI.hpp>
#include <DovEngine/Script.hpp>
#include "FirstPerson.hpp"
#include <QImage>
#include <iostream>
using namespace Dov;
static void check(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
int main(int argc, char **argv) {
    setLogSink([](auto text) { std::cerr << text << "\n"; });
    auto dir = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / uuid();
    auto p = Project::create(dir, "FirstPersonShooter", "First Person Shooter");
    auto s = p.load();
    auto scripts = p.root() / "Assets/Scripts";
    Script::World world;
    world.start(s, scripts);
    check(!world.errors(), "compile");
    auto value = [&](std::string key) { return s.values.at({key, 0}); };
    auto tick = [&](Script::Keys keys = {}, float dt = .016f) {
        world.advance(s, dt, keys);
        check(!world.errors(), "script");
    };
    tick();
    check(s.captureMouse && value("remaining") == 10 && value("cells") == 12, "start");
    auto cam = *s.camera();
    auto gpu = renderer();
    auto capture = [&](const char *path) {
        auto f = compose(s, s.cameras.at(cam), s.world(cam), 16.f / 9, false, true);
        check(f.visible > 25 && !s.hud.empty(), "frame");
        auto &im = gpu->render(f, 960, 540);
        check(QImage(im.pixels.data(), 960, 540, QImage::Format_RGBA8888).save(path), "capture");
    };
    check(value("ahead") < -.96f, "front bearing");
    capture("Dock.png");
    tick({"B"});
    capture("Depot.png");
    tick({"2"});
    check(value("credits") == 30 && value("capacity") == 18, "buy");
    tick({"3"});
    check(value("credits") == 30 && s.values.find({"boost", 0}) == s.values.end(), "balance");
    tick({"B"});
    tick({"MOUSELEFT"});
    check(value("cells") == 11 && value("marker") > 0, "shot");
    tick({"R"});
    check(value("reload") > 0, "reload");
    for (int i = 0; i < 14; i++)
        tick({}, .1f);
    check(value("cells") == 18, "recharged");
    auto pilot = s.objects.front().id;
    check(s.bodies.at(pilot).mode == BodyMode::Character && s.bodies.at(pilot).grounded, "physics character");
    auto before = s.world(pilot)[3].z;
    tick({"W", "SHIFT", "SPACE"}, .016f);
    tick({"W", "SHIFT"}, .1f);
    check(s.world(pilot)[3].z < before - .8f && s.world(pilot)[3].y > 1, "walk jump");
    world.advance(s, .016f, {"MOUSERIGHT"}, {20, -10});
    check(s.cameras.at(cam).fov == 54 && value("yaw") < 0 && value("pitch") > 0, "aim");
    s.values[{"hp", 0}] = 0;
    tick({"ENTER"});
    check(value("hp") == 100 && value("shield") > 0, "reboot");
    world.stop(s);
    check(s.values.empty() && s.hud.empty() && !s.captureMouse, "stop");
    Scene small;
    addPilot(small, {0, .91, 0});
    auto target = addDrone(small, {0, 1.56, -8});
    small.scripts[target][0].values = {{"speed", 0}};
    auto block = small.create("Wall", "Cube");
    small.at(block).transform.position = {0, 1.56, -4};
    small.collisions[block] = {};
    auto hit = Physics::raycast(small, {0, 1.56, 0}, {0, 0, -1}, 20, small.objects.front().id);
    check(hit && hit->id == block && std::abs(hit->distance - 3.5) < .001, "nearest hit");
    s = small;
    world.start(s, scripts);
    for (int i = 0; i < 32; i++)
        tick({"MOUSELEFT"}, .1f);
    check(value("hp") == 100 && value("remaining") == 1, "occlusion");
    s.at(block).active = false;
    for (int i = 0; i < 34; i++)
        tick({}, .1f);
    check(value("hp") < 100, "AI attack");
    for (int i = 0; i < 10; i++)
        tick({"MOUSELEFT"}, .1f);
    check(value("won") == 1 && value("credits") == 85 && !s.enabled(target), "reward and victory");
    Scene test;
    auto group = test.create("Compound");
    auto &boxes = test.collisions[group].boxes;
    boxes.front().pose.position.x = -1;
    boxes.emplace_back().pose.position.x = 1;
    boxes.back().parts.front().shape = Shape::Sphere;
    Physics::merge(test.collisions[group], {0, 1});
    check(!Physics::raycast(test, {0, 0, 4}, {0, 0, -1}, 10), "compound gap");
    auto sphere = Physics::raycast(test, {1, 0, 4}, {0, 0, -1}, 10);
    check(sphere && std::abs(sphere->distance - 3.5f) < .001f, "sphere");
    check(!Physics::raycast(test, {1, 0, 4}, {0, 0, -1}, 2), "range");
    if (argc == 1)
        fs::remove_all(dir);
}
