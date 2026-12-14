#include <DovEngine/Physics.hpp>
#include <DovEngine/Project.hpp>
#include <DovEngine/Script.hpp>
#include <iostream>
#include <chrono>

using namespace Dov;
static void check(bool passed, const char *label) {
    if (!passed)
        throw std::runtime_error(label);
}
static Id box(Scene &s, Vec3 pos, Vec3 size = Vec3(1)) {
    auto id = s.create("Box", "Cube");
    s.at(id).transform.position = pos;
    s.at(id).transform.scale = size;
    s.collisions[id] = {};
    return id;
}
static Motion &body(Scene &s, const Id &id, BodyMode mode = BodyMode::Dynamic) {
    s.bodies[id].mode = mode;
    auto &m = s.motion[id];
    m.useGravity = false;
    return m;
}
static void step(Scene &s, int count) {
    for (int i = 0; i < count; ++i)
        Physics::step(s);
}
int main(int argc, char **argv) try {
    if (argc == 3 && std::string_view(argv[1]) == "--create-example") {
        Project::create(utf8Path(argv[2]), "PhysicsLab", "Physics Lab");
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--benchmark") {
        Scene s;
        auto floor = box(s, {7, -.5f, 15}, {30, 1, 42});
        s.collisions[floor].friction = .5f;
        for (int x = 0; x < 8; ++x)
            for (int z = 0; z < 16; ++z) {
                auto id = box(s, {2.f * x, .95f + .1f * (z % 4), 2.f * z});
                body(s, id).useGravity = true;
            }
        auto begin = std::chrono::steady_clock::now();
        step(s, 120);
        auto milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        std::cout << "128 dynamic bodies / 120 ticks / " << milliseconds / 120 << " ms per tick\n";
        return 0;
    }
    {
        Scene s;
        auto a = box(s, {-2, 0, 0}), b = box(s, {0, 0, 0});
        body(s, a).velocity.x = 6;
        body(s, b).mass = 2;
        s.bodies[a].restitution = 1;
        step(s, 22);
        check(std::abs(s.motion[a].velocity.x + 2) < .05f && std::abs(s.motion[b].velocity.x - 4) < .05f,
              "unequal mass elastic impact");
        auto json = s.serialize();
        check(Scene::parse(json).serialize() == json, "rigid body round trip");
    }
    {
        Scene s;
        auto wall = box(s, {2.5f, 0, 0}), crate = box(s, {0, 0, 0}), pusher = box(s, {-2, 0, 0});
        body(s, wall, BodyMode::Static).velocity.x = 10;
        body(s, crate);
        body(s, pusher, BodyMode::Kinematic).velocity.x = 2;
        s.bodies[pusher].continuous = true;
        step(s, 99);
        check(s.at(crate).transform.position.x > 1 && s.at(crate).transform.position.x < 1.53f &&
                  s.at(wall).transform.position.x == 2.5f,
              "kinematic pusher and fixed wall");
    }
    {
        Scene s;
        auto wall = box(s, {0, 0, 0}, {.02f, 3, 3});
        auto puck = box(s, {-3, 0, 0}, Vec3(.2));
        body(s, puck).velocity.x = 500;
        s.bodies[puck].continuous = true;
        step(s, 1);
        check(s.at(puck).transform.position.x < -.105f && std::abs(s.motion[puck].velocity.x) < 1,
              "continuous sweep against thin wall");
        body(s, puck).velocity.x = 500;
        s.at(puck).transform.position.x = -3;
        s.collisions[wall].mask = 0;
        step(s, 1);
        check(s.at(puck).transform.position.x > 0, "masked collision");
    }
    {
        Scene s;
        auto floor = box(s, {0, -.5f, 0}, {12, 1, 12});
        auto lower = box(s, {0, .52f, 0}), upper = box(s, {0, 1.56f, 0});
        body(s, lower).useGravity = true;
        body(s, upper).useGravity = true;
        s.collisions[floor].friction = .5f;
        step(s, 120);
        check(std::abs(s.at(lower).transform.position.y - .5f) < .03f &&
                  std::abs(s.at(upper).transform.position.y - 1.5f) < .03f,
              "stable stack");
        check(s.bodies[lower].idle >= .59f, "supported body sleeps");
        s.bodies[upper].torque.z = 2;
        step(s, 12);
        check(std::abs(s.bodies[upper].angularVelocity.z) > .03f, "applied torque wakes body");
    }
    {
        Scene s;
        auto a = box(s, {-2, .36f, 0}), b = box(s, {0, 0, 0});
        body(s, a).velocity.x = 5;
        body(s, b);
        step(s, 15);
        check(std::abs(s.bodies[b].angularVelocity.z) > .05f, "off-center hit rotates body");
    }
    {
        Scene s;
        box(s, {0, -.5f, 0}, {12, 1, 12});
        box(s, {1, .1f, 0}, {1, .2f, 2});
        auto actor = box(s, {-1, .5f, 0}, {.6f, 1, .6f});
        body(s, actor, BodyMode::Character).useGravity = true;
        step(s, 3);
        check(s.bodies[actor].grounded, "ground detection");
        s.motion[actor].velocity.x = 2;
        step(s, 57);
        check(s.at(actor).transform.position.x > .75f && s.at(actor).transform.position.y > .68f &&
                  s.bodies[actor].grounded,
              "character climbs step");
        s.motion[actor].velocity = {0, 4, 0};
        step(s, 12);
        check(s.at(actor).transform.position.y > 1.1f && !s.bodies[actor].grounded, "character jumps");
    }
    {
        Scene s;
        auto platform = box(s, {0, -.25f, 0}, {3, .5f, 3});
        auto actor = box(s, {0, .5f, 0}, {.5f, 1, .5f});
        body(s, platform, BodyMode::Kinematic).velocity.x = 1;
        body(s, actor, BodyMode::Character).useGravity = true;
        step(s, 61);
        check(s.bodies[actor].grounded && s.at(actor).transform.position.x > .95f,
              "platform carries character");
    }
    {
        Scene s;
        box(s, {0, -.55f, 0}, {16, 1, 16});
        auto ramp = box(s, {0, .48f, 0}, {4, .2f, 2});
        s.at(ramp).transform.rotation.z = 15;
        auto actor = box(s, {-2.8f, .45f, 0}, {.5f, 1, .5f});
        body(s, actor, BodyMode::Character).useGravity = true;
        s.motion[actor].velocity.x = 2;
        step(s, 86);
        check(s.at(actor).transform.position.x > -.14f && s.at(actor).transform.position.y > .95f &&
                  s.bodies[actor].grounded,
              "walkable ramp");
    }
    auto root = fs::temp_directory_path() / uuid();
    {
        Scene s;
        auto actor = box(s, {0, 0, 0});
        auto sensor = box(s, {0, 0, 0});
        s.collisions[sensor].trigger = true;
        s.scripts[actor] = {{"Trigger.dovscript"}};
        Script::World w;
        w.start(s, root, {{"Trigger.dovscript", R"(class Trigger extends Behaviour:
    override void onTriggerEnter():
        State.set("entered", 0, physics.other)
    override void onTriggerStay():
        State.set("stayed", 0, 1)
    override void onTriggerExit():
        State.set("exited", 0, 1)
)"}});
        w.advance(s, 1.f / 60);
        w.advance(s, 1.f / 60);
        Physics::setPosition(s, actor, {3, 0, 0});
        w.advance(s, 1.f / 60);
        check(!w.errors() && s.values.at({"entered", 0}) == 2 && s.values.at({"stayed", 0}) == 1 &&
                  s.values.at({"exited", 0}) == 1,
              "script enter stay exit");
        check(s.at(actor).transform.position.x == 3, "trigger doesn't block movement");
    }
    {
        auto lab = Project::create(root, "Physics Lab", "Physics Lab");
        auto scene = lab.load();
        Script::World w;
        w.start(scene, lab.root() / "Assets/Scripts");
        for (int i = 0; i < 180; ++i)
            w.advance(scene, 1.f / 60);
        check(!w.errors() && w.callbacks() > 180, "physics lab scene and scripts");
    }
    fs::remove_all(root);
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
