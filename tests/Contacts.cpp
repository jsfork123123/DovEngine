#include <DovEngine/Physics.hpp>
#include <DovEngine/Script.hpp>
using namespace Dov;
static void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
int main() {
    Scene s;
    auto id = s.create("Body", "Cube");
    auto &m = s.motion[id];
    auto &c = s.collisions[id];
    auto root = fs::temp_directory_path() / uuid();
    write(root / "Push.dovscript", R"(class Push extends Behaviour:
    override void start():
        motion.mass = 2
        motion.useGravity = false
        motion.force = Vector3(4, 0, 0)
        motion.impulse += Vector3(0, 6, 0)
        collision.friction = 0.5
)");
    s.scripts[id] = {{"Push.dovscript", {}}};
    Script::World w;
    w.start(s, root);
    for (int i = 0; i < 60; i++)
        w.advance(s, 1.f / 60);
    fs::remove_all(root);
    check(!w.errors() && glm::distance(m.velocity, Vec3(2, 3, 0)) < .0001f && m.impulse == Vec3(0) &&
              c.friction == .5f,
          "script forces");
    auto floor = s.create("Floor", "Cube");
    s.collisions[floor] = {};
    s.at(floor).transform.scale = {100, 1, 100};
    auto &t = s.at(id).transform;
    t.position = {0, 1, 0};
    m.force = Vec3(0);
    m.useGravity = true;
    m.velocity = {1, 0, 0};
    for (int i = 0; i < 60; i++)
        Physics::step(s);
    check(glm::length(m.velocity) < .00001f && t.position.y == 1, "friction");
    auto &wall = s.collisions[floor];
    s.at(floor).transform.scale = Vec3(1);
    t.scale = Vec3(.05f);
    for (auto shape : {Shape::Box, Shape::Cylinder, Shape::Sphere, Shape::Pyramid}) {
        wall.boxes[0].parts[0].shape = shape;
        t.position = {-3, 0, 0};
        Physics::setPosition(s, id, {10, 0, 0});
        check(t.position.x < -.26f && t.position.x > -.53f, "solid center");
        t.position = {.43f, 3, .43f};
        Physics::setPosition(s, id, {.43f, -3, .43f});
        if (shape == Shape::Box)
            check(t.position.y > .5f, "box");
        else if (shape == Shape::Pyramid)
            check(t.position.y < 0 && t.position.y > -.5f, "pyramid");
        else
            check(t.position.y == -3, "round corners");
    }
    wall.boxes[0].pose.position.x = -1;
    wall.boxes.emplace_back().pose.position.x = 1;
    Physics::merge(wall, {1, 0});
    check(wall.boxes.size() == 1 && wall.boxes.front().parts.size() == 2, "compound");
    t.position = {0, 3, 0};
    Physics::setPosition(s, id, {0, -3, 0});
    check(t.position.y == -3, "gap");
    wall.boxes.front().pose.rotation.z = 90;
    t.position = {0, 3, 0};
    Physics::setPosition(s, id, {0, -3, 0});
    check(t.position.y > 1.5f, "rotated compound");
    check(Scene::parse(s.serialize()).serialize() == s.serialize(), "roundtrip");
}
