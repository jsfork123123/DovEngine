#include <DovEngine/Physics.hpp>
#include <DovEngine/Script.hpp>
#include <iostream>
using namespace Dov;
static void check(bool pass, const char *name) {
    if (!pass)
        throw std::runtime_error(name);
}
static bool near(float a, float b) {
    return std::abs(a - b) < .0001f;
}
int main(int argc, char **argv) {
    auto root = fs::temp_directory_path() / uuid();
    for (int fps : {30, 60, 144}) {
        Scene s;
        auto a = s.create("Light", "Cube"), b = s.create("Heavy", "Cube"), c = s.create("Static", "Cube");
        s.motion[a] = {};
        s.motion[b].mass = 10;
        Script::World w;
        w.start(s, root);
        for (int i = 0; i < fps; i++)
            w.advance(s, 1.f / fps);
        float y = s.at(a).transform.position.y;
        std::cout << fps << " FPS: " << y << " m, " << s.motion[a].velocity.y << " m/s\n";
        check(near(y, -4.905f) && near(s.motion[a].velocity.y, -9.81f), "free fall");
        check(y == s.at(b).transform.position.y && s.at(c).transform.position.y == 0, "mass and opt-in");
        w.stop(s);
    }
    Scene s;
    auto id = s.create("Body", "Cube"), ground = s.create("Floor", "Cube");
    s.at(id).transform.position.y = 3;
    s.at(ground).transform.scale = {100, 1, 100};
    s.collisions[id] = {};
    s.collisions[ground] = {};
    s.motion[id].velocity.x = 1;
    for (int i = 0; i < 120; i++)
        Physics::step(s);
    check(near(s.at(id).transform.position.y, 1) && s.motion[id].velocity.y == 0 &&
              near(s.at(id).transform.position.x, 2),
          "rest and slide");
    s.at(id).active = false;
    auto saved = s.serialize();
    Physics::step(s);
    check(s.serialize() == saved, "inactive");
    s.at(id).active = true;
    auto parent = s.create("Parent");
    s.at(parent).transform.rotation.z = 90;
    s.at(parent).transform.scale = Vec3(2);
    s.at(id).parent = parent;
    s.at(id).transform.position = Vec3(0);
    s.collisions.erase(id);
    s.gravity = {0, -4, 0};
    s.motion[id].velocity = Vec3(0);
    for (int i = 0; i < 60; i++)
        Physics::step(s);
    check(near(s.world(id)[3].y, -2), "world space gravity");
    write(root / "Move.dovscript", R"(class Move extends Behaviour:
    override void start():
        motion.mass = 4
        motion.useGravity = false
        motion.velocity = Vector3(1, 0, 0)
        physics.gravity.y = -7
    override void fixedUpdate(float deltaTime):
        motion.acceleration.x = motion.mass
)");
    s.scripts[id] = {{"Move.dovscript", {}}};
    Script::World w;
    w.start(s, root);
    for (int i = 0; i < 60; i++)
        w.advance(s, 1.f / 60);
    check(!w.errors() && s.gravity.y == -7 && near(s.world(id)[3].x, 3) && near(s.world(id)[3].y, -2),
          "script and fixed clock");
    auto copy = Scene::parse(s.serialize());
    check(copy.serialize() == s.serialize(), "round trip");
    auto clone = copy.duplicate(id);
    check(copy.motion.at(clone).mass == 4 && !copy.motion.at(clone).useGravity, "duplicate");
    copy.erase(clone);
    check(!copy.motion.contains(clone), "erase");
    s.motion.at(id).mass = 0;
    bool rejected = false;
    try {
        Scene::parse(s.serialize());
    } catch (const std::exception &) {
        rejected = true;
    }
    check(rejected, "invalid mass");
    check(argc == 2, "missing sample");
    auto sample = Scene::parse(read(argv[1]));
    Script::World demo;
    demo.start(sample, root);
    for (int i = 0; i < 120; ++i)
        demo.advance(sample, 1.f / 60);
    for (auto box : {"box1", "box10"})
        check(near(sample.at(box).transform.position.y, .5f) && sample.motion.at(box).velocity.y == 0,
              "FreeFall sample floor");
    fs::remove_all(root);
}
