#include "FirstPerson.hpp"
#include <DovEngine/Project.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
namespace Dov {
using J = nlohmann::json;
Scene makeSkyPilot();
Scene physicsLab();
Scene audioLab();
Scene uiLab();
void writeUiLab(const fs::path &assets);
void generateAudioLabClip(const fs::path &directory);
void writePhysicsLabScripts(const fs::path &scripts);
void writePilotScripts(const fs::path &directory);
static void checkName(const std::string &n) {
    if (n.empty() || n.size() > 120 || n.find_first_of("\\/:*?\"<>|") != std::string::npos ||
        n.back() == ' ' || n.back() == '.' || n == ".")
        throw std::runtime_error("Choose a valid project name");
}
static fs::path prepare(const fs::path &base, const std::string &n) {
    checkName(n);
    auto folder = fs::absolute(base) / utf8Path(n);
    if (!fs::create_directories(folder))
        throw std::runtime_error("This project folder already exists");
    return folder;
}
static void folders(const fs::path &root) {
    for (auto name : {"Models", "Textures", "Materials", "Scripts", "Audio", "Animations", "Shaders",
                      "Prefabs", "Scenes", "Fonts"})
        fs::create_directories(root / "Assets" / name);
    for (auto name : {"Cache", "Builds", "ProjectSettings"})
        fs::create_directories(root / name);
}
Scene Project::load() const {
    return Scene::parse(read(mainScene()));
}
void Project::save() const {
    checkName(name);
    write(file,
          J{{"version", 1}, {"name", name}, {"api", api}, {"profile", profile}, {"scene", entry}}.dump(2));
}
Project Project::open(const fs::path &file) {
    auto j = J::parse(read(file));
    if (j.at("version") != 1)
        throw std::runtime_error("Unknown project version");
    Project p{fs::absolute(file), j.at("name"), j.at("api"), j.at("profile"), j.at("scene")};
    checkName(p.name);
    std::replace(p.entry.begin(), p.entry.end(), '\\', '/');
    auto path = utf8Path(p.entry);
    if (path.has_root_path() || path.extension() != ".dovscene" ||
        std::find(path.begin(), path.end(), "..") != path.end())
        throw std::runtime_error("Invalid scene path");
    return p;
}
Project Project::create(const fs::path &base, std::string n, std::string type, std::string api,
                        std::string profile) {
    auto scene = sample(type);
    auto folder = prepare(base, n);
    folders(folder);
    Project p{folder / utf8Path(n + ".dovproject"), n, api, profile};
    if (type == "First Person Shooter") installGameplay(folder / "Assets" / "Scripts");
    if (type == "Physics Lab") writePhysicsLabScripts(folder / "Assets/Scripts");
    if (type == "Audio Lab") generateAudioLabClip(folder / "Assets/Audio");
    if (type == "Game UI Lab") writeUiLab(folder / "Assets");
    if (type == "Sky Pilot")
        writePilotScripts(folder / "Assets" / "Scripts");
    write(p.mainScene(), scene.serialize());
    p.save();
    return p;
}
Project Project::duplicate(const fs::path &base, std::string n) const {
    auto dest = fs::weakly_canonical(base / utf8Path(n));
    auto rel = dest.lexically_relative(fs::canonical(root()));
    if (!rel.empty() && *rel.begin() != "..")
        throw std::runtime_error("Choose a location outside the source project");
    auto folder = prepare(base, n);
    for (auto name : {"Assets", "ProjectSettings"})
        if (fs::exists(root() / name))
            fs::copy(root() / name, folder / name,
                     fs::copy_options::recursive | fs::copy_options::skip_symlinks);
    folders(folder);
    Project p{folder / utf8Path(n + ".dovproject"), n, api, profile, entry};
    p.save();
    return p;
}
Scene Project::sample(std::string type) {
    if (type == "Audio Lab") return audioLab();
    if (type == "Game UI Lab") return uiLab();
    if (type == "Physics Lab") return physicsLab();
    if (type == "First Person Shooter") return firstPersonScene();
    if (type == "Sky Pilot")
        return makeSkyPilot();
    if (type == "Core Demo")
        return Scene::demo();
    Scene s;
    auto c = s.create("Main Camera", "Camera");
    s.at(c).transform = {{5, 4, 8}, {-19, 32, 0}};
    if (type == "Empty 2D") {
        s.cameras[c].skybox = false;
        s.cameras[c].orthographic = true;
        s.at(c).transform = {{0, 0, 10}};
        return s;
    }
    if (type == "Empty 3D")
        return s;
    if (type != "Beacon Island")
        throw std::runtime_error("Unknown template");
    s.cameras[c].background = {.16f, .24f, .33f};
    s.cameras[c].orthographic = true;
    s.cameras[c].orthoSize = 4.8f;
    s.at(c).transform = {{7.7f, 7.8f, 11.0f}, {-26, 35, 0}};
    auto sun = s.create("Afternoon sun", "Light");
    s.at(sun).transform = {{3, 6, 3}, {-48, -32, 0}};
    s.lights[sun].intensity = 1.12f;
    s.lights[sun].shadows = true;
    s.cameras[c].skybox = true;
    auto object = [&](Id parent, std::string name, std::string shape, Vec3 pos, Vec3 size, Vec3 rgb) {
        auto id = s.create(name, shape);
        s.at(id).transform = {pos, {}, size};
        s.at(id).parent = parent;
        s.meshes[id].albedo = rgb;
        return id;
    };
    Vec3 ivory{.99, .91, .72}, red{.95, .27, .15}, slate{.15, .23, .30}, sand{.94, .72, .44},
        water{.13, .66, .72};
    auto base = s.create("Tidal shelf");
    object(base, "Lagoon", "Cube", {0, -.55, 0}, {8, .38, 7}, water);
    object(base, "Sandstone", "Cylinder", {-.55, -.26, 0}, {5.9, .65, 5.3}, sand);
    object(base, "Grass", "Cylinder", {-.55, .09, 0}, {5.45, .14, 4.85}, {.38, .73, .47});
    auto tower = s.create("Lighthouse");
    s.at(tower).transform.position = {-.7, .15, -.35};
    object(tower, "Foundation", "Cylinder", {0, .1, 0}, {2, .25, 2}, slate);
    for (int i = 0; i < 5; i++) {
        float width = 1.55f - .09f * i;
        object(tower, "Tier " + std::to_string(i + 1), "Cylinder", {0, .53f + i * .65f, 0},
               {width, .66f, width}, i % 2 ? red : ivory);
    }
    object(tower, "Gallery", "Cylinder", {0, 3.55, 0}, {1.75, .16, 1.75}, slate);
    object(tower, "Lamp", "Cylinder", {0, 3.98, 0}, {.96, .74, .96}, {1, .76, .22});
    object(tower, "Canopy", "Cylinder", {0, 4.4, 0}, {1.5, .16, 1.5}, red);
    object(tower, "Cap", "Sphere", {0, 4.42, 0}, {1.24, .75, 1.24}, red);
    for (int i = 0; i < 4; i++)
        object(tower, "Post", "Cube", {i & 1 ? .42f : -.42f, 3.97f, i & 2 ? .42f : -.42f}, {.08, .75, .08},
               slate);
    auto beam = object(tower, "Weather vane", "Cube", {0, 5.06, 0}, {.11, .66, .11}, slate);
    s.spins[beam].degrees = {0, 65, 0};
    object(beam, "Flag", "Cube", {2.8, .24, 0}, {5, .36, .55}, red);
    object(tower, "Door", "Cube", {0, .7, .76}, {.49, 1, .12}, slate);
    auto pier = s.create("Pier");
    s.at(pier).transform.position = {1, 0, 1.75};
    for (int i = 0; i < 8; i++)
        object(pier, "Plank", "Cube", {0, .17f, i * .245f}, {1, .13f, .222f}, {.79, .49, .28});
    for (int i = 0; i < 4; i++)
        object(pier, "Pile", "Cylinder", {i & 1 ? .51f : -.51f, .01f, i & 2 ? 1.6f : .36f}, {.14, .86, .14},
               slate);
    auto trees = s.create("Pines");
    for (Vec3 p : {Vec3(-2, 0, 1), Vec3(1, 0, -1), Vec3(1.48, 0, -.37), Vec3(-2.44, 0, -.65)}) {
        object(trees, "Trunk", "Cylinder", p + Vec3(0, .52f, 0), {.2, .9, .2}, {.46, .28, .18});
        object(trees, "Crown", "Capsule", p + Vec3(0, 1.1, 0), {1.27, 1.36, 1.27}, {.09, .49, .31});
    }
    auto foam = s.create("Ripples");
    for (int i = 0; i < 15; i++) {
        float x = float((i * 37) % 70) / 10 - 3.5f, z = float((i * 23) % 60) / 10 - 3;
        if ((x + .55f) * (x + .55f) + z * z > 8)
            object(foam, "Ripple", "Cube", {x, -.35, z}, {.52, .012, .05}, {.7, .95, .94});
    }
    return s;
}
} // namespace Dov
