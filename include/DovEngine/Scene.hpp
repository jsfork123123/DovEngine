#pragma once
#include <set>
#include "Core.hpp"
#include <map>
#include <array>
#include <optional>
#include <stdexcept>
namespace Dov {
struct Object {
    Id id, parent;
    std::string name, tag = "Untagged";
    int layer = 0;
    bool active = true;
    Transform transform;
};
struct Sampling {
    int filter = 2, wrap = 0, anisotropy = 1, maxSize = 8192;
    bool compress = false;
    auto operator<=>(const Sampling &) const = default;
};
struct Mesh {
    std::string shape = "Cube";
    Vec3 albedo{0.16f, 0.76f, 0.88f};
    std::string texture;
    float roughness = .68f, metallic = 0;
    Sampling sampling;
    // Normal, metallic, roughness, ambient occlusion, emission.
    std::array<std::string,5> maps{};
    glm::vec2 tiling{1}, offset{0};
    Vec3 emission{1};
    float strength=0, opacity=1, cutoff=.5f, normalScale=1;
    bool doubleSided=true, blend=false, castShadows=true, receiveShadows=true;
};
void saveMaterialFile(const fs::path&,const Mesh&);
Mesh loadMaterialFile(const fs::path&);
struct Motion {
    float mass = 1.f;
    Vec3 velocity{0}, acceleration{0}; // World units, independent of parent scale.
    bool useGravity = true;
    Vec3 force{0}, impulse{0};
};
enum class BodyMode { Static, Dynamic, Kinematic, Character };
struct RigidBody {
    BodyMode mode = BodyMode::Dynamic;
    float restitution = 0;
    Vec3 angularVelocity{0}, torque{0}; // World axes, radians per second and newton metres.
    bool continuous = false, allowSleep = true;
    float stepHeight = .3f, slope = 45;
    // Simulation state. These fields are reset when loading or duplicating the object.
    float idle = 0;
    bool grounded = false;
};
enum class Shape { Box, Cylinder, Pyramid, Sphere };
struct Part {
    Shape shape = Shape::Box;
    Mat4 basis{1};
};
struct Hitbox {
    Transform pose;
    std::vector<Part> parts{Part{}};
};
struct Collision {
    bool enabled = true;
    float friction = 0;
    std::vector<Hitbox> boxes{Hitbox{}};
    bool trigger = false;
    unsigned layer = 0, mask = 65535;
};
struct AudioSource {
    std::string clip;
    float volume = 1, nearDistance = 1, farDistance = 25;
    bool enabled = true, spatial = true, loop = false, playOnStart = true;
};
struct AudioListener {
    float volume = 1;
    bool enabled = true;
};
struct AudioCommand {
    unsigned sequence = 0;
    bool play = false;
};
struct Spin {
    Vec3 degrees{0, 45, 0};
};
struct Light {
    Vec3 color{1};
    float intensity = 1;
    bool shadows = false;
    int type = 0; // 0 directional, 1 point, 2 spot
    float range = 10, inner = 20, outer = 35;
};
struct ScriptComponent {
    std::string file;
    std::map<std::string, float> values;
    bool enabled = true;
};
struct ShadowSettings {
    int resolution=1024, filter=1;
    float distance=60, bias=.0003f, normalBias=.02f;
};
struct PostSettings {
    bool hdr=false, aces=true;
    float exposure=0;
    int aa=0; // 0 off, 1 FXAA, 2/4/8 MSAA
    float bloom=0,threshold=1,contrast=1,saturation=1,vignette=0;
    float ssao=0,radius=.5f,dof=0,focus=6,blur=0,ssr=0;
    Vec3 grade{1};
    bool effects() const {
        return bloom>0 || contrast!=1 || saturation!=1 || vignette>0 || ssao>0 || dof>0 || blur>0 || ssr>0 || grade!=Vec3(1);
    }
};
struct Atmosphere {
    float wind=.025f,haze=1,fog=0,base=0,height=0,falloff=.2f;
    bool sync=false;
    float phase=0;
};
enum class WidgetKind { Panel, Text, Image, Button, Progress };
struct GameWidget {
    std::string id, group, text, image;
    WidgetKind kind = WidgetKind::Panel;
    glm::vec2 anchor{.5f}, offset{0}, size{200, 56};
    Vec3 color{.18f,.23f,.31f}, ink{1};
    float opacity=1, progress=0, textHeight=22;
    bool enabled=true;
};
struct GameCanvas {
    glm::vec2 reference{1280,720}, portraitReference{0};
    std::string modalGroup;
    std::vector<GameWidget> widgets;
};
struct GameUiState {
    std::map<std::string,bool> groups;
    std::map<std::string,std::string> text;
    std::map<std::string,float> progress;
    std::string hovered, pressed, focused;
    std::set<std::string> clicks;
};
struct HudLine {
    std::string text;
    float x, y, size;
    Vec3 color;
};
struct AmbientLight {
    Vec3 color{1};
    float intensity = .2f;
};
struct FogVolume {
    float radius = 8.f, density = .08f;
};
struct LodGroup {
    float distance = 25.f;
    std::string farShape = "Cube";
};
struct Scene {
    // Play-session data only. Cleared on stop and excluded from scene files.
    std::vector<HudLine> hud;
    GameCanvas canvas;
    GameUiState ui;
    bool captureMouse = false;
    std::map<std::pair<std::string, int>, float> values;
    Atmosphere air;
    std::map<Id,PostSettings> volumes;
    PostSettings post;
    ShadowSettings shadows;
    Vec3 ambient{.18f};
    std::string environment;
    float environmentPower=1;
    std::vector<Object> objects;
    std::map<Id, Mesh> meshes;
    std::map<Id, Camera> cameras;
    std::map<Id, Spin> spins;
    Vec3 gravity{0, -9.81f, 0};
    std::map<Id, Motion> motion;
    std::map<Id, AudioSource> audioSources;
    std::map<Id, AudioListener> audioListeners;
    std::map<Id, AudioCommand> audioCommands; // Transient script commands, excluded from scene files.
    std::map<Id, RigidBody> bodies;
    std::map<Id, Collision> collisions;
    std::map<Id, Light> lights;
    std::map<Id, std::vector<ScriptComponent>> scripts;
    std::map<Id, Vec3> constantForces;
    std::map<Id, AmbientLight> ambientLights;
    std::map<Id, FogVolume> fogVolumes;
    std::map<Id, LodGroup> lodGroups;
    Vec3 appliedForce(const Id &id, Vec3 force) const;
    Id create(std::string name, std::string shape = "Empty");
    Object &at(const Id &id);
    const Object &at(const Id &id) const;
    bool contains(const Id &id) const;
    bool enabled(const Id &id) const;
    void reparent(const Id &child, const Id &parent);
    void erase(const Id &id);
    Id duplicate(const Id &id, Id root = {});
    Mat4 world(const Id &id) const;
    std::optional<Id> camera() const;
    void tick(float seconds);
    std::string serialize() const;
    static Scene parse(std::string_view data);
    static Scene demo();
};
} // namespace Dov
