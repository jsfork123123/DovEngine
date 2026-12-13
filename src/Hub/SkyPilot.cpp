#include <DovEngine/Project.hpp>
#include <cmath>

namespace Dov {
void writePilotScripts(const fs::path &directory) {
    write(directory / "Pilot.dovscript", R"(import dov.engine
import dov.input

class Pilot extends Behaviour:
    public float speed = 4
    public float bank = 28

    override void start():
        Debug.log("Pilot ready! WASD to fly, Shift to boost, Space to change the sky.")

    override void update(float deltaTime):
        float x = Input.getAxis("Horizontal")
        float y = Input.getAxis("Vertical")
        transform.position += Vector3(x, y, 0) * speed * deltaTime
        transform.position.x = Math.clamp(transform.position.x, -3.2, 3.2)
        transform.position.y = Math.clamp(transform.position.y, 0.9, 5.0)
        float ease = Math.min(1, deltaTime * 6)
        transform.rotation.z += (-x * bank - transform.rotation.z) * ease
        transform.rotation.x += (y * 14 - transform.rotation.x) * ease

        if Input.getKeyDown("Space"):
            if sky.hour < 16:
                sky.hour = 17.4
            else:
                if sky.hour < 20:
                    sky.hour = 22
                else:
                    sky.hour = 14
)");
    write(directory / "Sunlight.dovscript", R"(import dov.engine

class Sunlight extends Behaviour:
    public float daylight = 1.48
    public float moonlight = 0.28

    override void lateUpdate(float deltaTime):
        if sky.hour >= 19 or sky.hour < 5:
            light.intensity = moonlight
        else:
            light.intensity = daylight
)");
    write(directory / "Drift.dovscript", R"(import dov.engine
import dov.input

class Drift extends Behaviour:
    public float speed = 6
    public float distance = 55

    override void update(float deltaTime):
        float step = speed * deltaTime
        if Input.getKey("Shift"):
            step *= 2
        transform.position.z += step
        if transform.position.z > 9:
            transform.position.z -= distance
)");
}
Scene makeSkyPilot() {
    Scene s;
    auto c = s.create("Main Camera", "Camera");
    s.cameras[c].hour = 17.4f;
    s.cameras[c].clouds = .42f;
    s.at(c).transform = {{0, 4.42, 7.3}, {-7, 0, 0}};
    auto part = [&](Id parent, std::string name, std::string shape, Vec3 pos, Vec3 size, Vec3 color,
                    Vec3 rotation = Vec3{}) {
        auto id = s.create(name, shape);
        auto &o = s.at(id);
        o.parent = parent;
        o.transform = {pos, rotation, size};
        s.meshes[id].albedo = color;
        return id;
    };
    Vec3 coral{1, .20, .095}, ivory{1, .945, .80}, blue{.105, .195, .315}, gold{1, .68, .085};
    auto plane = s.create("Glider");
    s.at(plane).transform.position = {0, 2.24, 0};
    s.scripts[plane].push_back({"Pilot.dovscript"});
    auto sun = s.create("Evening light", "Light");
    s.at(sun).transform = {{4, 6, 3}, {-45, -35, 0}};
    s.lights[sun].intensity = 1.48;
    s.scripts[sun].push_back({"Sunlight.dovscript"});
    part(plane, "Fuselage", "Sphere", {0, 0, 0}, {.75, .71, 2.78}, coral);
    part(plane, "Canopy", "Sphere", {0, .26, -.17}, {.57, .55, 1.08}, blue);
    part(plane, "Collar", "Cylinder", {0, 0, -1.03}, {.62, .28, .62}, ivory, {90, 0, 0});
    part(plane, "Fin", "Cube", {0, .34, 1.04}, {.11, .69, .38}, coral, {16, 0, 0});
    part(plane, "Fin cap", "Cube", {0, .65, 1.13}, {.116, .105, .39}, ivory, {16, 0, 0});
    part(plane, "Stabilizer", "Cube", {0, .10, 1.02}, {1.34, .075, .36}, coral);
    for (float side : {-1.f, 1.f}) {
        part(plane, "Wing", "Cube", {side * 1.14f, .02, -.16}, {2.11, .115, .74}, coral,
             {0, -side * 7, side * 4});
        part(plane, "Stripe", "Cube", {side * 1.68f, .058, -.095}, {.24, .127, .755}, ivory,
             {0, -side * 7, side * 4});
        part(plane, "Wingtip", "Cube", {side * 2.15f, .12, -.035}, {.095, .22, .73}, blue,
             {0, -side * 7, side * 12});
        part(plane, "Tail stripe", "Cube", {side * .5f, .1, 1.02}, {.095, .083, .366}, ivory);
    }
    auto prop = part(plane, "Propeller", "Cube", {0, 0, -1.46}, {.105, 1.68, .065}, blue);
    s.spins[prop].degrees = {0, 0, 810};
    part(plane, "Hub", "Sphere", {0, 0, -1.44}, {.31, .31, .36}, gold);

    for (Vec3 pos : {Vec3(-2.05, 3.8, -7), Vec3(2.65, 1.93, -25), Vec3(1.42, 4.9, -43)}) {
        auto gate = s.create("Sun ring");
        s.at(gate).transform.position = pos;
        s.scripts[gate].push_back({"Drift.dovscript"});
        for (int i = 0; i < 20; i++) {
            float a = glm::radians(i * 18.f);
            part(gate, "Arc", "Cube", {1.72f * std::cos(a), 1.72f * std::sin(a), 0}, {.559, .175, .19},
                 i % 5 == 0 ? ivory : gold, {0, 0, i * 18.f + 90});
        }
    }
    int index = 0;
    for (Vec3 pos : {Vec3(-6.9, .45, -3), Vec3(8, 1.8, -6), Vec3(-10, 3.9, -16), Vec3(6.7, .3, -24),
                     Vec3(-8.1, -.7, -31), Vec3(15, 4, -42)}) {
        auto land = s.create("Sky islet");
        s.at(land).transform = {pos, {0, index * 37.f, 0}, Vec3(1.f + (index % 3) * .28f)};
        s.scripts[land].push_back({"Drift.dovscript"});
        part(land, "Granite", "Sphere", {0, -1.9, 0}, {4.25, 4, 3.9}, {.36, .29, .43});
        part(land, "Cliff", "Cylinder", {0, -.52, 0}, {4.75, 1, 4.35}, {.61, .39, .33});
        part(land, "Meadow", "Cylinder", {0, .095, 0}, {4.88, .3, 4.46}, {.42, .78, .39});
        for (float x : {-.86f, .52f}) {
            float h = x < 0 ? 1.08f : .76f;
            part(land, "Trunk", "Cylinder", {x, .61, x * .55f}, {.145, .89, .145}, {.35, .20, .16});
            part(land, "Crown", "Sphere", {x, h + .4f, x * .55f}, {1.31f * h, 1.96f * h, 1.29f * h},
                 {.10, .54, .39});
        }
        ++index;
    }
    return s;
}
} // namespace Dov
