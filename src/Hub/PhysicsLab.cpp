#include <DovEngine/Scene.hpp>

namespace Dov {
Scene physicsLab() {
    Scene scene;
    auto box = [&](const char *name, Vec3 pos, Vec3 size, Vec3 color) {
        auto id = scene.create(name, "Cube");
        auto &t = scene.at(id).transform;
        t.position = pos;
        t.scale = size;
        scene.meshes[id].albedo = color;
        scene.collisions[id].friction = .6f;
        return id;
    };
    auto camera = scene.create("Camera", "Camera");
    scene.at(camera).transform.position = {9, 8, 13};
    scene.at(camera).transform.rotation = {-24, 34, 0};
    auto sun = scene.create("Sun", "Light");
    scene.at(sun).transform.rotation = {-47, -24, 0};
    box("Floor", {0, -.25f, 0}, {16, .5f, 15}, {.25f, .31f, .39f});
    box("Wall", {4, 1, 1.3f}, {.4f, 2, 4}, {.33f, .40f, .48f});
    auto push = box("Kinematic pusher", {-4, .48f, 1.3f}, {1, .95f, 1.5f}, {.83f, .36f, .20f});
    scene.bodies[push].mode = BodyMode::Kinematic;
    scene.bodies[push].continuous = true;
    scene.motion[push].velocity.x = 2;
    auto crate = box("Dynamic crate", {-1, .5f, 1.3f}, {1, 1, 1}, {.83f, .67f, .33f});
    scene.bodies[crate] = {};
    scene.motion[crate] = {};
    for (int i = 0; i < 3; ++i) {
        auto item = box("Stack crate", {2, .51f + i * 1.01f, -2}, {1, 1, 1}, {.80f, .58f, .26f});
        scene.bodies[item] = {};
        scene.motion[item] = {};
    }
    auto ramp = box("Ramp", {-1, .38f, -3}, {4, .2f, 2}, {.38f, .55f, .52f});
    scene.at(ramp).transform.rotation.z = 13;
    box("Step", {-2, .12f, 4}, {2, .24f, 1.5f}, {.30f, .53f, .48f});
    auto platform = box("Moving platform", {-4, .25f, -2}, {2, .5f, 1.8f}, {.34f, .45f, .72f});
    scene.bodies[platform].mode = BodyMode::Kinematic;
    scene.motion[platform].velocity.z = .6f;
    scene.scripts[platform].push_back({"LabPlatform.dovscript"});
    auto player = box("Character", {-4, 1, -2}, {.7f, 1, .7f}, {.32f, .78f, .85f});
    scene.bodies[player].mode = BodyMode::Character;
    scene.motion[player] = {};
    scene.scripts[player].push_back({"LabPlayer.dovscript"});
    auto sensor = box("Trigger", {0, .6f, 4}, {1.4f, 1.2f, 1.4f}, {.52f, .34f, .69f});
    scene.meshes[sensor].opacity = .26f;
    scene.meshes[sensor].blend = true;
    scene.collisions[sensor].trigger = true;
    return scene;
}

void writePhysicsLabScripts(const fs::path &scripts) {
    write(scripts / "LabPlatform.dovscript", R"(class LabPlatform extends Behaviour:
    override void fixedUpdate(float dt):
        if transform.position.z > 3:
            motion.velocity.z = -0.6
        if transform.position.z < -3:
            motion.velocity.z = 0.6
)");
    write(scripts / "LabPlayer.dovscript", R"(class LabPlayer extends Behaviour:
    override void update(float dt):
        float x = Input.getAxis("Horizontal")
        float z = Input.getAxis("Vertical")
        motion.velocity.x = x * 3
        motion.velocity.z = -z * 3
        if Input.getKeyDown("Space") and body.grounded:
            motion.velocity.y = 5

    override void onTriggerEnter():
        Debug.log("Entered trigger")

    override void onTriggerExit():
        Debug.log("Exited trigger")
)");
}
} // namespace Dov
