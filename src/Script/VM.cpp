#include "Internal.hpp"
#include <DovEngine/AssetIdentity.hpp>
#include <DovEngine/Physics.hpp>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <random>
namespace Dov::Script {
fs::path location(const fs::path &directory, const std::string &filename) {
    auto part = utf8Path(filename);
    if (filename.size() > 175 || part.has_root_path() || part.has_parent_path() ||
        part.extension() != ".dovscript" || filename.find_first_of("/\\:") != filename.npos ||
        filename.find('\0') != filename.npos)
        throw std::runtime_error("Expected a .dovscript filename inside Assets/Scripts");
    auto file = directory / part;
    if (fs::is_symlink(file) || fs::is_symlink(directory))
        throw std::runtime_error("Script links are not supported");
    return file;
}
std::string source(const fs::path &directory, const std::string &filename) {
    auto path=AssetIdentity::resolve(directory,filename);
    if (path.extension()!=".dovscript" || fs::is_symlink(directory))
        throw std::runtime_error("Expected a .dovscript file in Assets/Scripts");
    if (fs::file_size(path) > 65536)
        throw Diagnostic(1, "Script exceeds 64 KiB");
    return read(path);
}
std::string starter(const std::string &name) {
    return "class " + name + R"( extends Behaviour:
    override void awake():
        pass

    override void onEnable():
        pass

    override void start():
        pass

    override void fixedUpdate(float dt):
        pass

    override void update(float dt):
        pass

    override void lateUpdate(float dt):
        pass

    override void onDisable():
        pass

    override void onDestroy():
        pass
)";
}
namespace {
struct Instance {
    Id id;
    size_t index;
    std::string file;
    Code code;
    std::vector<Vec3> slots;
    bool started = false, active = false, failed = false;
    int messages = 0;
};
struct Context {
    Scene &scene;
    Instance &self;
    const Keys &keys;
    const Keys &previous;
    float dt, elapsed;
    glm::vec2 mouse;
    std::mt19937 &rng;
    int other = 0;
    int line{};
    int handle(const Id &id) const {
        for (size_t i=0;i<scene.objects.size();++i)
            if (scene.objects[i].id==id) return int(i)+1;
        return 0;
    }
    int integer(float v) const {
        if (!(std::abs(v)<=1.e7f) || std::trunc(v)!=v) error("Expected integer key");
        return int(v);
    }
    const Id &object(float v) const {
        int key=integer(v);
        if (key<1 || size_t(key)>scene.objects.size()) error("Invalid scene handle");
        return scene.objects[key-1].id;
    }
    bool held(const std::string &k) const { return keys.contains(k); }
    [[noreturn]] void error(const std::string &text) const { throw Diagnostic(line, text); }
    Motion &localMotion() {
        if (!scene.motion.contains(self.id)) error("motion requires a Motion component");
        return scene.motion.at(self.id);
    }
    AudioSource &localAudio() {
        auto source=scene.audioSources.find(self.id);
        if (source==scene.audioSources.end()) error("audio requires Audio Source");
        return source->second;
    }
    RigidBody &localBody() {
        auto body = scene.bodies.find(self.id);
        if (body == scene.bodies.end()) error("body requires Rigid Body");
        return body->second;
    }
    template<class Map>
    auto &component(Map &map, const char *name) {
        auto value = map.find(self.id);
        if (value == map.end()) error(std::string("Property requires ") + name);
        return value->second;
    }
    Vec3 &vec(int index) {
        auto &transform = scene.at(self.id).transform;
        switch (index) {
        case Position:
            return transform.position;
        case Rotation:
            return transform.rotation;
        case Scale:
            return transform.scale;
        case Color:
            if (scene.meshes.contains(self.id))
                return scene.meshes.at(self.id).albedo;
            error("renderer.color requires a Mesh Renderer");
        case ConstantForce: return component(scene.constantForces, "Constant Force");
        case AmbientColor: return component(scene.ambientLights, "Ambient Light").color;
        case Gravity: return scene.gravity;
        case AngularVelocity: return localBody().angularVelocity;
        case Torque: return localBody().torque;
        case MotionVelocity: return localMotion().velocity;
        case MotionForce: return localMotion().force;
        case MotionImpulse: return localMotion().impulse;
        case MotionAcceleration: return localMotion().acceleration;
        case Ambient: return scene.ambient;
        case LightColor:
            if (scene.lights.contains(self.id)) return scene.lights.at(self.id).color;
            error("light.color requires a Light");
        case CameraColor:
            if (scene.cameras.contains(self.id)) return scene.cameras.at(self.id).background;
            error("camera.background requires a Camera");
        case SpinSpeed:
            if (scene.spins.contains(self.id)) return scene.spins.at(self.id).degrees;
            error("spin.degrees requires a Spin component");
        default:
            return self.slots.at(size_t(index));
        }
    }
    Camera &localCamera() {
        if (!scene.cameras.contains(self.id)) error("camera property requires a Camera");
        return scene.cameras.at(self.id);
    }
    Mesh &localMesh() {
        if (!scene.meshes.contains(self.id)) error("renderer property requires a Mesh Renderer");
        return scene.meshes.at(self.id);
    }
    Light &localLight() {
        if (!scene.lights.contains(self.id)) error("light property requires a Light");
        return scene.lights.at(self.id);
    }
    float &scalar(int index) {
        if (index == Delta)
            return dt;
        if (index == Elapsed)
            return elapsed;
        switch (index) {
        case AmbientIntensity: return component(scene.ambientLights, "Ambient Light").intensity;
        case FogRadius: return component(scene.fogVolumes, "Fog Volume").radius;
        case FogDensity: return component(scene.fogVolumes, "Fog Volume").density;
        case LodDistance: return component(scene.lodGroups, "LOD Group").distance;
        case LightPower: return localLight().intensity;
        case LightRange: return localLight().range;
        case LightInner: return localLight().inner;
        case LightOuter: return localLight().outer;
        case EnvironmentPower: return scene.environmentPower;
        case Wind: return scene.air.wind;
        case Haze: return scene.air.haze;
        case Fog: return scene.air.fog;
        case FogBase: return scene.air.base;
        case FogHeight: return scene.air.height;
        case FogFalloff: return scene.air.falloff;
        case Roughness: return localMesh().roughness;
        case Metallic: return localMesh().metallic;
        case CameraFov: return localCamera().fov;
        case CameraNear: return localCamera().nearPlane;
        case CameraFar: return localCamera().farPlane;
        case CameraSize: return localCamera().orthoSize;
        default: break;
        }
        auto camera = scene.camera();
        if (!camera)
            error("No active camera for sky");
        auto &cam = scene.cameras.at(*camera);
        return index == Hour ? cam.hour : cam.clouds;
    }
    Vec3 fetch(Reference r) {
        switch (r.slot) {
        case AmbientIntensity: case FogRadius: case FogDensity: case LodDistance:
            return Vec3(scalar(r.slot));
        case AudioVolume: return Vec3(localAudio().volume);
        case ContactOther: return Vec3(float(other));
        case Grounded: return Vec3(float(localBody().grounded));
        case IsCharacter: return Vec3(float(scene.bodies.contains(self.id) && scene.bodies.at(self.id).mode == BodyMode::Character));
        case MouseX: return Vec3(mouse.x);
        case MouseY: return Vec3(mouse.y);
        case Friction:
            if (!scene.collisions.contains(self.id)) error("friction requires Collision");
            return Vec3(scene.collisions.at(self.id).friction);
        case MotionMass: return Vec3(localMotion().mass);
        case UseGravity: return Vec3(float(localMotion().useGravity));
        case SyncSun: return Vec3(float(scene.air.sync));
        case Wind: case Haze: case Fog: case FogBase: case FogHeight: case FogFalloff:
            return Vec3(scalar(r.slot));
        case LightType: return Vec3(float(localLight().type));
        case LightRange: case LightInner: case LightOuter: case EnvironmentPower: return Vec3(scalar(r.slot));
        case LightShadows: return Vec3(float(localLight().shadows));
        case CameraOrtho: return Vec3(float(localCamera().orthographic));
        case CameraSky: return Vec3(float(localCamera().skybox));
        case ObjectActive: return Vec3(float(scene.at(self.id).active));
        case ObjectLayer: return Vec3(float(scene.at(self.id).layer));
        case HasMesh: return Vec3(float(scene.meshes.contains(self.id)));
        case HasCamera: return Vec3(float(scene.cameras.contains(self.id)));
        case HasLight: return Vec3(float(scene.lights.contains(self.id)));
        case HasSpin: return Vec3(float(scene.spins.contains(self.id)));
        case Forward: case Right: case Up: {
            const auto m = scene.at(self.id).transform.orientation();
            Vec3 v = r.slot == Forward ? -Vec3(m[2]) : r.slot == Right ? Vec3(m[0]) : Vec3(m[1]);
            return r.part < 0 ? v : Vec3(v[r.part]);
        }
        default: break;
        }
        if (r.slot <= Hour && r.slot >= CameraSize)
            return Vec3(scalar(r.slot));
        auto &v = vec(r.slot);
        return r.part < 0 ? v : Vec3(v[r.part]);
    }
    void assign(Reference r, Vec3 v) {
        for (int i = 0; i < 3; i++)
            if (!(std::abs(v[i]) <= 1.e7f))
                error("Value out of range");
        switch (r.slot) {
        case AmbientIntensity: scalar(r.slot) = glm::clamp(v.x, 0.f, 16.f); return;
        case FogRadius: case LodDistance: scalar(r.slot) = glm::clamp(v.x, .01f, 100000.f); return;
        case FogDensity: scalar(r.slot) = glm::clamp(v.x, 0.f, 4.f); return;
        case LightShadows: localLight().shadows = v.x != 0; return;
        case CameraOrtho: localCamera().orthographic = v.x != 0; return;
        case CameraSky: localCamera().skybox = v.x != 0; return;
        case ObjectActive: scene.at(self.id).active = v.x != 0; return;
        case ObjectLayer: scene.at(self.id).layer = int(glm::clamp(v.x, 0.f, 31.f)); return;
        case CameraNear:
            if (!(v.x > 0 && v.x < localCamera().farPlane)) error("Invalid camera near plane");
            localCamera().nearPlane = v.x; return;
        case CameraFar:
            if (!(v.x > localCamera().nearPlane)) error("Invalid camera far plane");
            localCamera().farPlane = v.x; return;
        case CameraFov: localCamera().fov = glm::clamp(v.x, 1.f, 178.f); return;
        case CameraSize: localCamera().orthoSize = glm::clamp(v.x, .01f, 100000.f); return;
        case Roughness: case Metallic: case Clouds:
            scalar(r.slot) = glm::clamp(v.x, 0.f, 1.f); return;
        case Friction:
            if (!scene.collisions.contains(self.id)) error("friction requires Collision");
            scene.collisions.at(self.id).friction = glm::clamp(v.x, 0.f, 2.f); return;
        case AudioVolume: localAudio().volume=glm::clamp(v.x,0.f,1.f); return;
        case MotionMass:
            if (v.x <= 0) error("Mass must be positive");
            localMotion().mass = v.x;
            return;
        case UseGravity: localMotion().useGravity = v.x != 0; return;
        case SyncSun: scene.air.sync=v.x!=0;return;
        case Wind: scalar(r.slot)=glm::clamp(v.x,-10.f,10.f);return;
        case FogBase: scalar(r.slot)=glm::clamp(v.x,-10000.f,10000.f);return;
        case Haze: case FogFalloff: scalar(r.slot)=glm::clamp(v.x,0.f,10.f);return;
        case Fog: case FogHeight: scalar(r.slot)=glm::clamp(v.x,0.f,1.f);return;
        case LightType: localLight().type=std::clamp(int(v.x),0,2); return;
        case LightRange: scalar(r.slot)=glm::clamp(v.x,.01f,100000.f); return;
        case LightInner: scalar(r.slot)=glm::clamp(v.x,0.f,89.f); return;
        case LightOuter: scalar(r.slot)=glm::clamp(v.x,.1f,89.f); return;
        case EnvironmentPower: case LightPower: scalar(r.slot) = glm::clamp(v.x, 0.f, 100000.f); return;
        case Hour: scalar(r.slot) = glm::mod(v.x, 24.f); return;
        case Forward: case Right: case Up: case MouseX: case MouseY:
        case HasMesh: case HasCamera: case HasLight: case HasSpin: case Delta: case Elapsed:
            error("Read-only property");
        default: break;
        }
        auto &to = vec(r.slot);
        if (r.part >= 0) {
            float a = v.x;
            v = to;
            v[r.part] = a;
        }
        if (r.slot == Scale && glm::any(glm::lessThan(glm::abs(v), Vec3(.0001f))))
            error("Scale cannot be zero");
        if (r.slot == Color || r.slot == LightColor || r.slot == Ambient || r.slot == CameraColor)
            v = glm::clamp(v, Vec3(0), Vec3(1));
        if (r.slot == Position) {
            Physics::setPosition(scene, self.id, v);
            return;
        }
        to = v;
    }
    void message(const std::string &s) {
        if (self.messages++ < 10)
            log(self.file + "  " + s.substr(0, 512));
    }
    int remaining = 12000;
    std::vector<const Function *> calls;
    std::optional<Vec3> execute(const Block &code) {
        std::vector<Vec3> stack;
        stack.reserve(16);
        auto pop = [&]() {
            if (stack.empty())
                error("Empty stack");
            auto v = stack.back();
            stack.pop_back();
            return v;
        };
        auto num = [&](float x) { stack.push_back(Vec3(x)); };

        for (size_t pc = 0; pc < code.size();) {
            const auto &op = code[pc++];
            line = op.line;
            if (--remaining <= 0)
                error("Instruction limit reached. Check the loop condition.");
            switch (op.op) {
            case Op::Self: num(float(handle(self.id))); break;
            case Op::Random: num(std::generate_canonical<float,24>(rng)); break;
            case Op::PlayAudio:
            case Op::StopAudio: {
                localAudio();
                auto &command=scene.audioCommands[self.id];
                ++command.sequence;
                command.play=op.op==Op::PlayAudio;
                break;
            }
            case Op::Capture: scene.captureMouse=pop().x!=0; break;
            case Op::Find: {
                int index=0;
                for (auto &obj:scene.objects)
                    if (obj.name==op.text) {index=handle(obj.id); break;}
                num(float(index));
                break;
            }
            case Op::WorldPosition:
            case Op::WorldForward: {
                auto m=scene.world(object(pop().x));
                stack.push_back(op.op==Op::WorldPosition ? Vec3(m[3]) : glm::normalize(-Vec3(m[2])));
                break;
            }
            case Op::Raycast: {
                float ignore=pop().x, distance=pop().x;
                auto direction=pop(), origin=pop();
                auto hit=Physics::raycast(scene,origin,direction,distance,ignore==0?Id{}:object(ignore));
                num(hit ? float(handle(hit->id)) : 0.f);
                break;
            }
            case Op::GetValue: {
                auto it=scene.values.find({op.text,integer(pop().x)});
                num(it==scene.values.end()?0.f:it->second);
                break;
            }
            case Op::SetValue: {
                float value=pop().x;
                auto key=std::make_pair(op.text,integer(pop().x));
                if (!std::isfinite(value) || (scene.values.size()>=4096 && !scene.values.contains(key)))
                    error("Invalid state value or too many keys");
                scene.values[key]=value;
                break;
            }
            case Op::UiClicked:
                num(float(scene.ui.clicks.contains(op.text)));
                break;
            case Op::UiShow: {
                auto show = pop().x != 0;
                if (!std::ranges::any_of(scene.canvas.widgets,[&](auto &w){return w.group==op.text;}))
                    error("Unknown UI group '" + op.text + "'");
                scene.ui.groups[op.text]=show;
                break;
            }
            case Op::UiProgress:
            case Op::UiText: {
                auto split=op.text.find('\0');
                auto id=op.text.substr(0,split);
                auto widget=std::ranges::find(scene.canvas.widgets,id,&GameWidget::id);
                if (widget==scene.canvas.widgets.end()) error("Unknown UI widget '" + id + "'");
                if (op.op==Op::UiProgress) {
                    if (widget->kind!=WidgetKind::Progress) error("UI.progress requires a progress bar");
                    float value=pop().x;
                    if (!std::isfinite(value)) error("Invalid progress");
                    scene.ui.progress[id]=std::clamp(value,0.f,1.f);
                } else {
                    if (widget->kind!=WidgetKind::Text && widget->kind!=WidgetKind::Button)
                        error("UI.text requires text or a button");
                    auto caption=op.text.substr(split+1);
                    if (op.target) {
                        auto value=pop().x;
                        if (!std::isfinite(value)) error("Invalid UI text value");
                        if (auto mark=caption.find("{}"); mark!=caption.npos)
                            caption.replace(mark,2,std::to_string(int(std::clamp(value,-1e7f,1e7f))));
                    }
                    scene.ui.text[id]=caption.substr(0,160);
                }
                break;
            }
            case Op::Hud: {
                float number=pop().x;
                Vec3 color=pop();
                float size=pop().x,y=pop().x,x=pop().x;
                if (scene.hud.size()>=128 || !(size>0 && size<=.5f && std::abs(x)<=2 && std::abs(y)<=2))
                    error("Invalid HUD layout");
                auto text=op.text.substr(0,100);
                if (auto pos=text.find("{}");pos!=text.npos)
                    text.replace(pos,2,std::to_string(int(glm::clamp(number,-1.e7f,1.e7f))));
                scene.hud.push_back({text,x,y,size,glm::clamp(color,Vec3(0),Vec3(1))});
                break;
            }
            case Op::Load:
                stack.push_back(fetch(op.variable));
                break;
            case Op::Store:
                assign(op.variable, pop());
                break;
            case Op::Constant:
                stack.push_back(op.value);
                break;
            case Op::Call: {
                const auto &fn = self.code->functions.at(op.text);
                if (calls.size() >= 32 || std::find(calls.begin(), calls.end(), &fn) != calls.end())
                    error("Recursive call or more than 32 nested calls");
                for (auto it = fn.parameters.rbegin(); it != fn.parameters.rend(); ++it)
                    assign(it->second, pop());
                calls.push_back(&fn);
                auto value = execute(fn.body);
                calls.pop_back();
                line = op.line;
                if (value) stack.push_back(*value);
                break;
            }
            case Op::ReturnValue: return pop();
            case Op::Return: return {};
            case Op::Jump:
                pc = op.target;
                break;
            case Op::BranchFalse:
                if (!pop().x)
                    pc = op.target;
                break;
            case Op::Vec: {
                float z = pop().x, y = pop().x, x = pop().x;
                stack.emplace_back(x, y, z);
                break;
            }
            case Op::Negate:
                stack.push_back(-pop());
                break;
            case Op::Not:
                num(!pop().x);
                break;
            case Op::Sin:
                num(std::sin(pop().x));
                break;
            case Op::Cos:
                num(std::cos(pop().x));
                break;
            case Op::Abs:
                num(std::abs(pop().x));
                break;
            case Op::Tan: num(std::tan(pop().x)); break;
            case Op::VecLength: num(glm::length(pop())); break;
            case Op::VecNormalize: {
                auto v = pop();
                auto length = glm::length(v);
                stack.push_back(length > 1.e-8f ? v / length : Vec3(0));
                break;
            }
            case Op::Floor: num(std::floor(pop().x)); break;
            case Op::Ceil: num(std::ceil(pop().x)); break;
            case Op::Lerp: {
                float t = pop().x, b = pop().x, a = pop().x;
                num(a + (b - a) * t);
                break;
            }
            case Op::Sqrt: {
                auto n = pop().x;
                if (n < 0)
                    error("Negative square root");
                num(std::sqrt(n));
                break;
            }
            case Op::Clamp: {
                float hi = pop().x, lo = pop().x, v = pop().x;
                if (hi < lo)
                    error("Reversed clamp bounds");
                num(std::clamp(v, lo, hi));
                break;
            }
            case Op::Key:
                num(held(op.text));
                break;
            case Op::Pressed:
                num(held(op.text) && !previous.contains(op.text));
                break;
            case Op::Released:
                num(!held(op.text) && previous.contains(op.text));
                break;
            case Op::Axis:
                if (op.text == "Mouse X") num(mouse.x);
                else if (op.text == "Mouse Y") num(mouse.y);
                else if (op.text == "WASDHorizontal") num(held("D") - held("A"));
                else if (op.text == "WASDVertical") num(held("W") - held("S"));
                else if (op.text == "Horizontal")
                    num((held("D") || held("RIGHT")) - (held("A") || held("LEFT")));
                else
                    num((held("W") || held("UP")) - (held("S") || held("DOWN")));
                break;
            case Op::Text:
                message(op.text);
                break;
            case Op::Print:
            case Op::PrintVec: {
                Vec3 v = pop();
                std::ostringstream s;
                s << v.x;
                if (op.op == Op::PrintVec)
                    s << ", " << v.y << ", " << v.z;
                message(s.str());
                break;
            }
            default: {
                Vec3 b = pop(), a = pop();
                switch (op.op) {
                case Op::Add:
                    stack.push_back(a + b);
                    break;
                case Op::Subtract:
                    stack.push_back(a - b);
                    break;
                case Op::Multiply:
                    stack.push_back(a * b);
                    break;
                case Op::Divide:
                    if (b.x == 0)
                        error("Division by zero");
                    stack.push_back(a / b.x);
                    break;
                case Op::Less:
                    num(a.x < b.x);
                    break;
                case Op::Greater:
                    num(a.x > b.x);
                    break;
                case Op::LessEq:
                    num(a.x <= b.x);
                    break;
                case Op::GreaterEq:
                    num(a.x >= b.x);
                    break;
                case Op::Equal:
                    num(a.x == b.x);
                    break;
                case Op::Different:
                    num(a.x != b.x);
                    break;
                case Op::And:
                    num(a.x && b.x);
                    break;
                case Op::Or:
                    num(a.x || b.x);
                    break;
                case Op::VecDot:
                    num(glm::dot(a, b));
                    break;
                case Op::VecCross:
                    stack.push_back(glm::cross(a, b));
                    break;
                case Op::Pow:
                    num(std::pow(a.x, b.x));
                    break;
                case Op::Atan2:
                    num(std::atan2(a.x, b.x));
                    break;
                case Op::Min:
                    num(std::min(a.x, b.x));
                    break;
                case Op::Max:
                    num(std::max(a.x, b.x));
                    break;
                default:
                    error("Unsupported opcode");
                }
            }
            }
        }
        return {};
    }
};
} // namespace
struct World::State {
    std::mt19937 rng{std::random_device{}()};
    std::vector<Instance> instances;
    std::vector<Failure> failures;
    size_t callbacks = 0;
    void record(const std::string &file, const Id &object, const std::string &event,
                const std::exception &error) {
        auto diagnostic = dynamic_cast<const Diagnostic *>(&error);
        failures.push_back({file, event, error.what(), object, diagnostic ? diagnostic->line : 0});
        log("Script error in " + file + " / " + (event == "load" ? "" : event + " / ") + error.what());
    }
    float elapsed = 0;
    double accumulator = 0;
    Keys keys, previous;
    glm::vec2 mouse{0};
    std::vector<Physics::ContactPair> contacts;
    bool watchesContacts = false;
    void call(Scene &s, Instance &ins, const std::string &name, float dt = 0, int other = 0) {
        if (ins.failed || !ins.code->events.contains(name))
            return;
        ++callbacks;
        try {
            Context{s, ins, keys, previous, dt, elapsed, mouse, rng, other}.execute(ins.code->events.at(name));
        } catch (const std::exception &e) {
            ins.failed = true;
            record(ins.file, ins.id, name, e);
        }
    }
    void notify(Scene &s, const Physics::ContactPair &pair, int phase) {
        auto name = contactEvents[pair.trigger][phase];
        for (auto &ins : instances) {
            if (!ins.active || !s.enabled(ins.id) || !ins.code->events.contains(name)) continue;
            const Id *other = ins.id == pair.a ? &pair.b : ins.id == pair.b ? &pair.a : nullptr;
            if (!other) continue;
            auto match = std::ranges::find(s.objects, *other, &Object::id);
            auto handle = match == s.objects.end() ? 0 : int(match - s.objects.begin()) + 1;
            call(s, ins, name, float(Physics::fixedStep), handle);
        }
    }
    void physics(Scene &s) {
        if (!watchesContacts) {
            Physics::step(s);
            return;
        }
        std::vector<Physics::ContactPair> current;
        Physics::step(s, &current);
        for (auto &pair : contacts)
            if (!std::binary_search(current.begin(), current.end(), pair)) notify(s,pair,2);
        for (auto &pair : current)
            notify(s,pair,std::binary_search(contacts.begin(),contacts.end(),pair)?1:0);
        contacts = std::move(current);
    }
    void sync(Scene &s, Instance &ins) {
        bool enabled = s.contains(ins.id) && s.enabled(ins.id) && s.scripts.contains(ins.id) &&
                       ins.index < s.scripts.at(ins.id).size() &&
                       s.scripts.at(ins.id)[ins.index].file == ins.file &&
                       s.scripts.at(ins.id)[ins.index].enabled;
        if (ins.active == enabled)
            return;
        ins.active = enabled;
        if (enabled && !ins.started)
            call(s, ins, "awake");
        call(s, ins, enabled ? "onEnable" : "onDisable");
        if (enabled && !ins.started) {
            call(s, ins, "start");
            ins.started = true;
        }
    }
};
World::World() : state(std::make_unique<State>()) {}
World::~World() = default;
void World::start(Scene &s, const fs::path &dir, const SourceOverrides &overrides) {
    state = std::make_unique<State>();
    s.values.clear(); s.hud.clear(); s.audioCommands.clear(); s.ui={}; s.captureMouse=false;
    std::map<std::string, Code> cache;
    for (const auto &o : s.objects) {
        if (!s.scripts.contains(o.id))
            continue;
        auto &components = s.scripts.at(o.id);
        for (size_t index = 0; index < components.size(); ++index) {
            auto &sc = components[index];
            try {
                if (!cache.contains(sc.file)) {
                    auto replacement = overrides.find(sc.file);
                    cache[sc.file] = compile(replacement == overrides.end() ? source(dir, sc.file) : replacement->second);
                }
                auto code = cache.at(sc.file);
                Instance inst{o.id, index, sc.file, code, code->initial};
                for (auto &[key, slot] : code->overrides)
                    if (sc.values.contains(key))
                        inst.slots.at(slot) = Vec3(sc.values.at(key));
                for (auto &[event, block] : code->events)
                    if (contactEvent(event)) state->watchesContacts = true;
                state->instances.push_back(std::move(inst));
            } catch (const std::exception &e) {
                state->record(sc.file, o.id, "load", e);
            }
        }
    }
    for (auto &ins : state->instances)
        state->sync(s, ins);
}
void World::advance(Scene &s, float dt, const Keys &down, glm::vec2 mouseDelta) {
    if (!(dt > 0 && std::isfinite(dt)))
        return;
    s.hud.clear();
    state->previous = std::move(state->keys);
    state->keys = down;
    state->mouse = mouseDelta;
    state->elapsed += dt;
    state->accumulator += std::min(dt, .1f);
    for (auto &ins : state->instances) {
        ins.messages = 0;
        state->sync(s, ins);
    }
    auto run = [&](const std::string &name, float step) {
        for (auto &ins : state->instances)
            if (ins.active)
                state->call(s, ins, name, step);
    };
    constexpr double fixed = Physics::fixedStep;
    state->mouse = glm::vec2(0);
    while (state->accumulator >= fixed) {
        run("fixedUpdate", float(fixed));
        state->physics(s);
        state->accumulator -= fixed;
    }
    s.tick(dt);
    state->mouse = mouseDelta;
    run("update", dt);
    run("lateUpdate", dt);
    s.ui.clicks.clear();
    state->mouse = glm::vec2(0);
}
void World::stop(Scene &s) {
    for (auto &ins : state->instances)
        if (ins.started) {
            if (ins.active)
                state->call(s, ins, "onDisable");
            state->call(s, ins, "onDestroy");
        }
    state->instances.clear();
    s.values.clear(); s.hud.clear(); s.audioCommands.clear(); s.ui={}; s.captureMouse=false;
}
int World::errors() const {
    return int(state->failures.size());
}
const std::vector<Failure> &World::failures() const {
    return state->failures;
}
size_t World::callbacks() const {
    return state->callbacks;
}
} // namespace Dov::Script
