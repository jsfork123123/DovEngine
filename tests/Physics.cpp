#include <DovEngine/Physics.hpp>
#include <DovEngine/Script.hpp>
#include <cmath>
#include <iostream>
using namespace Dov;
static void check(bool result, const char *why) {
    if (!result)
        throw std::runtime_error(why);
}
static bool near(float a, float b) { return std::abs(a - b) < 0.0001f; }
int main() {
    Scene scene;
    auto player = scene.create("Player", "Cube");
    auto wall = scene.create("Wall", "Cube");
    scene.collisions[player] = {};
    scene.collisions[wall] = {};
    scene.at(wall).transform.position = {3, 0, 0};
    scene.at(wall).transform.scale = {1, 4, 4};
    Physics::setPosition(scene, player, {100, 0, 0});
    check(near(scene.at(player).transform.position.x, 2), "swept wall collision");
    check(!Physics::overlaps(Physics::bounds(scene, player), Physics::bounds(scene, wall)), "no penetration");
    Physics::setPosition(scene, player, {3, 0, 1});
    check(near(scene.at(player).transform.position.x, 2) &&
          near(scene.at(player).transform.position.z, 1), "wall sliding");
    Physics::setPosition(scene, player, {-5, 0, 1});
    check(near(scene.at(player).transform.position.x, -5), "move away from wall");
    scene.collisions[wall].enabled = false;
    Physics::setPosition(scene, player, {5, 0, 0});
    check(near(scene.at(player).transform.position.x, 5), "disabled obstacle");
    scene.collisions[wall].enabled = true;
    scene.at(wall).active = false;
    Physics::setPosition(scene, player, {-5, 0, 0});
    check(near(scene.at(player).transform.position.x, -5), "inactive obstacle");
    scene.at(wall).active = true;
    Physics::setPosition(scene, player, {100, 0, 0});
    check(near(scene.at(player).transform.position.x, 2), "reenabled wall");
    auto saved = scene.serialize();
    check(Scene::parse(saved).serialize() == saved, "collision serialization");
    auto clone = scene.duplicate(player);
    check(scene.collisions.contains(clone), "collision duplication");
    scene.erase(clone);
    check(!scene.collisions.contains(clone), "collision deletion");
    scene.at(player).transform.position = {4, 0, 0};
    Physics::setPosition(scene, player, {-50, 0, 0});
    check(near(scene.at(player).transform.position.x, 4), "negative sweep");
    scene.at(player).transform.position = {2.25f, 0, 0};
    Physics::setPosition(scene, player, {3, 0, 0});
    check(near(scene.at(player).transform.position.x, 2.25f), "overlap cannot move deeper");
    Physics::setPosition(scene, player, {0, 0, 0});
    check(near(scene.at(player).transform.position.x, 0), "overlap can escape");
    {
        Scene hierarchy;
        auto parent = hierarchy.create("Parent");
        auto child = hierarchy.create("Child", "Cube");
        auto barrier = hierarchy.create("Barrier", "Cube");
        hierarchy.reparent(child, parent);
        hierarchy.at(parent).transform.position.x = 2;
        hierarchy.at(parent).transform.scale = {2, 1, 1};
        hierarchy.at(barrier).transform.position.x = 6;
        hierarchy.collisions[child] = {};
        hierarchy.collisions[barrier] = {};
        Physics::setPosition(hierarchy, child, {100, 0, 0});
        check(near(hierarchy.world(child)[3].x, 4.5f), "parent-space sweep");
        hierarchy.at(child).transform.rotation.y = 90;
        auto box = Physics::bounds(hierarchy, child);
        check(near(box.max.x - box.min.x, 2), "rotated world bounds");
        hierarchy.at(parent).active = false;
        Physics::setPosition(hierarchy, child, {10, 0, 0});
        check(near(hierarchy.at(child).transform.position.x, 10), "inactive parent");
    }
    {
        Scene floorScene;
        auto body = floorScene.create("Body", "Cube");
        auto floor = floorScene.create("Floor", "Cube");
        floorScene.collisions[body] = {};
        floorScene.collisions[floor] = {};
        floorScene.at(body).transform.position.y = 5;
        floorScene.at(floor).transform.scale = {20, 1, 20};
        Physics::setPosition(floorScene, body, {0, -100, 0});
        check(near(floorScene.at(body).transform.position.y, 1), "vertical sweep");
    }
    auto root = fs::temp_directory_path() / uuid();
    write(root / "Move.dovscript", R"(class Move extends Behaviour:
    override void update(float deltaTime):
        transform.position.x += 100
)");
    scene.at(player).transform.position = Vec3(0);
    scene.scripts[player] = {{"Move.dovscript", {}}};
    Script::World world;
    world.start(scene, root);
    world.advance(scene, .1f);
    check(world.errors() == 0 && near(scene.at(player).transform.position.x, 2), "script integration");
    world.stop(scene);
    fs::remove_all(root);
    std::cout << "DovPhysics collision tests passed\n";
}
