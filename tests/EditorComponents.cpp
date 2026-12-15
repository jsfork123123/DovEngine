#include <DovEngine/Physics.hpp>
#include <DovEngine/RHI.hpp>
#include <DovEngine/Script.hpp>
#include <bit>
#include <cmath>

using namespace Dov;
static void check(bool result, const char *description) {
    if (!result)
        throw std::runtime_error(description);
}
static bool near(float a, float b) {
    return std::abs(a - b) < .001f;
}
int main() {
    Scene scene;
    const auto id = scene.create("Object", "Sphere");
    scene.motion[id].mass = 2;
    scene.motion[id].useGravity = false;
    scene.bodies[id] = {};
    scene.constantForces[id] = {12, 0, 0};
    scene.ambientLights[id] = {{1, .5f, .25f}, .4f};
    scene.fogVolumes[id] = {5.f, .2f};
    scene.lodGroups[id] = {6.f, "Cube"};

    auto packed = scene.serialize();
    scene = Scene::parse(packed);
    check(scene.serialize() == packed, "all new components round-trip");
    auto clone = scene.duplicate(id);
    check(scene.constantForces.contains(clone) && scene.ambientLights.contains(clone) &&
              scene.fogVolumes.contains(clone) && scene.lodGroups.contains(clone),
          "component duplication");
    scene.erase(clone);
    check(!scene.constantForces.contains(clone) && !scene.ambientLights.contains(clone) &&
              !scene.fogVolumes.contains(clone) && !scene.lodGroups.contains(clone),
          "component deletion");

    Camera camera;
    camera.skybox = false;
    auto frame = [&](float distance, bool indexed) {
        return compose(scene, camera, glm::translate(Mat4(1), Vec3(0, 0, distance)), 1, false, indexed);
    };
    for (bool indexed : {false, true}) {
        const auto close = frame(3, indexed);
        const auto distant = frame(12, indexed);
        check(near(std::bit_cast<float>(close.texels.at(11)), scene.ambient.x + .4f), "ambient lighting");
        check(std::bit_cast<float>(close.texels.at(17)) > 0 &&
                  std::bit_cast<float>(distant.texels.at(17)) == 0,
              "fog falloff and outside radius");
        if (indexed)
            check(close.batches.at(0).mesh->indices.size() > distant.batches.at(0).mesh->indices.size() &&
                      distant.batches.at(0).mesh->indices.size() == 36,
                  "indexed LOD");
        else
            check(close.vertices.size() > distant.vertices.size() && distant.vertices.size() == 36,
                  "legacy LOD");
    }
    scene.lodGroups.at(id).farShape = "None";
    check(frame(12, false).vertices.empty() && frame(12, true).batches.empty(), "LOD distance culling");
    scene.at(id).active = false;
    const auto inactive = frame(3, true);
    check(near(std::bit_cast<float>(inactive.texels.at(11)), scene.ambient.x) &&
              std::bit_cast<float>(inactive.texels.at(17)) == 0,
          "inactive volume and light");
    scene.at(id).active = true;

    for (int i = 0; i < 60; ++i)
        Physics::step(scene);
    check(near(scene.motion.at(id).velocity.x, 6.f), "constant force on dynamic rigid body");
    scene.bodies.at(id).mode = BodyMode::Static;
    auto saved = scene.at(id).transform.position;
    Physics::step(scene);
    check(scene.at(id).transform.position == saved, "static body ignores constant force");
    scene.bodies.erase(id);
    scene.motion.erase(id);
    Physics::step(scene);
    check(scene.at(id).transform.position == saved, "constant force without Motion is inert");
    scene.motion[id].useGravity = false;
    Physics::step(scene);
    check(scene.motion.at(id).velocity.x > 0, "constant force on legacy Motion");

    scene.scripts[id].push_back({"Components.dovscript"});
    Script::World world;
    world.start(scene, {}, {{"Components.dovscript", R"(class Components extends Behaviour:
    override void start():
        constantForce.force.x = 24
        ambientLight.intensity = ambientLight.intensity + 1
        ambientLight.color.y = 0.3
        fogVolume.density = 0.4
        fogVolume.radius = 9
        lodGroup.distance = 8
)"}});
    check(world.failures().empty(), "DovScript component bindings");
    check(near(scene.constantForces.at(id).x, 24) && near(scene.ambientLights.at(id).intensity, 1.4f) &&
              near(scene.ambientLights.at(id).color.y, .3f) && near(scene.fogVolumes.at(id).density, .4f) &&
              near(scene.fogVolumes.at(id).radius, 9) && near(scene.lodGroups.at(id).distance, 8),
          "DovScript component reads and writes");
    world.stop(scene);
}
