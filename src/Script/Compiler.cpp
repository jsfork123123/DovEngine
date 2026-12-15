#include "Internal.hpp"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>

namespace Dov::Script {
namespace {
constexpr auto Num = Type::Number, Vec = Type::Vector;
struct Cursor {
    const Statement &st;
    size_t i = 0;
    [[noreturn]] void fail(const std::string &msg) const { throw Diagnostic(st.line, msg); }
    std::string peek() const { return i < st.tokens.size() ? st.tokens[i] : ""; }
    bool take(const std::string &s) {
        if (peek() != s)
            return false;
        ++i;
        return true;
    }
    void expect(const std::string &s) {
        if (!take(s))
            fail("Expected '" + s + "'");
    }
    std::string next() {
        if (i >= st.tokens.size())
            fail("Expected a value");
        return st.tokens[i++];
    }
    void end() {
        if (i != st.tokens.size())
            fail("Unexpected '" + peek() + "'");
    }
    std::string name() {
        auto s = next();
        if (!(std::isalpha(static_cast<unsigned char>(s[0])) || s[0] == '_') || s.find('.') != s.npos ||
            s == "true" || s == "false")
            fail("Invalid identifier '" + s + "'");
        return s;
    }
    bool quoted() const {
        auto s = peek();
        return !s.empty() && (s[0] == '"' || s[0] == '\'');
    }
    std::string literal() {
        if (!quoted())
            fail("Expected a quoted string");
        auto s = next();
        return s.substr(1, s.size() - 2);
    }
    float number() {
        if (take("true"))
            return 1;
        if (take("false"))
            return 0;
        bool neg = take("-");
        auto s = next();
        float v{};
        auto parsed = std::from_chars(s.data(), s.data() + s.size(), v);
        if (parsed.ec != std::errc{} || parsed.ptr != s.data() + s.size() || !std::isfinite(v))
            fail("Expected a finite numeric constant");
        return neg ? -v : v;
    }
};
using Symbols = std::map<std::string, Reference>;
const Symbols builtins = {{"transform.position", {Position, Vec}},
                          {"transform.rotation", {Rotation, Vec}},
                          {"transform.scale", {Scale, Vec}},
                          {"renderer.color", {Color, Vec}},
                          {"motion.velocity", {MotionVelocity, Vec}},
                          {"motion.force", {MotionForce, Vec}},
                          {"constantForce.force", {ConstantForce, Vec}},
                          {"ambientLight.color", {AmbientColor, Vec}},
                          {"ambientLight.intensity", {AmbientIntensity}},
                          {"fogVolume.radius", {FogRadius}}, {"fogVolume.density", {FogDensity}},
                          {"lodGroup.distance", {LodDistance}}, {"motion.impulse", {MotionImpulse, Vec}},
                          {"collision.friction", {Friction}}, {"audio.volume", {AudioVolume}},
                          {"body.angularVelocity", {AngularVelocity, Vec}}, {"body.torque", {Torque, Vec}},
                          {"body.grounded", {Grounded}}, {"physics.other", {ContactOther}},
                          {"body.isCharacter", {IsCharacter}},
                          {"motion.acceleration", {MotionAcceleration, Vec}},
                          {"motion.mass", {MotionMass}}, {"motion.useGravity", {UseGravity}},
                          {"physics.gravity", {Gravity, Vec}},
                          {"sky.hour", {Hour}},
                          {"sky.clouds", {Clouds}},
                          {"sky.wind",{Wind}}, {"sky.haze",{Haze}}, {"sky.fog",{Fog}},
                          {"sky.fogBase",{FogBase}},{"sky.heightFog",{FogHeight}},
                          {"sky.falloff",{FogFalloff}},{"sky.syncSun",{SyncSun}},
                          {"Time.time", {Elapsed}},
                          {"Time.deltaTime", {Delta}},
                          {"light.intensity", {LightPower}},
                          {"light.type", {LightType}}, {"light.range", {LightRange}},
                          {"light.innerAngle", {LightInner}}, {"light.outerAngle", {LightOuter}},
                          {"sky.ambient", {Ambient,Vec}}, {"sky.environmentPower", {EnvironmentPower}},
                          {"renderer.roughness", {Roughness}}, {"renderer.metallic", {Metallic}},
                          {"light.shadows", {LightShadows}}, {"light.color", {LightColor, Vec}},
                          {"camera.fov", {CameraFov}}, {"camera.nearPlane", {CameraNear}},
                          {"camera.farPlane", {CameraFar}}, {"camera.orthoSize", {CameraSize}},
                          {"camera.orthographic", {CameraOrtho}}, {"camera.skybox", {CameraSky}},
                          {"camera.background", {CameraColor, Vec}}, {"spin.degrees", {SpinSpeed, Vec}},
                          {"gameObject.active", {ObjectActive}}, {"gameObject.layer", {ObjectLayer}},
                          {"transform.forward", {Forward, Vec}}, {"transform.right", {Right, Vec}},
                          {"transform.up", {Up, Vec}}, {"Input.mouseX", {MouseX}}, {"Input.mouseY", {MouseY}},
                          {"gameObject.hasRenderer", {HasMesh}}, {"gameObject.hasCamera", {HasCamera}},
                          {"gameObject.hasLight", {HasLight}}, {"gameObject.hasSpin", {HasSpin}}};
struct Binary {
    int precedence;
    Op op;
};
const std::map<std::string, Binary> binary = {
    {"or", {1, Op::Or}},  {"and", {2, Op::And}},    {"==", {3, Op::Equal}},   {"!=", {3, Op::Different}},
    {"<", {4, Op::Less}}, {"<=", {4, Op::LessEq}},  {">", {4, Op::Greater}},  {">=", {4, Op::GreaterEq}},
    {"+", {5, Op::Add}},  {"-", {5, Op::Subtract}}, {"*", {6, Op::Multiply}}, {"/", {6, Op::Divide}}};
const std::map<std::string, std::pair<int, Op>> functions = {
    {"Scene.self", {0, Op::Self}}, {"Math.random", {0, Op::Random}},
    {"Scene.position", {1, Op::WorldPosition}}, {"Scene.forward", {1, Op::WorldForward}},
    {"Vector3", {3, Op::Vec}},  {"Math.sin", {1, Op::Sin}},    {"Math.cos", {1, Op::Cos}},
    {"Math.abs", {1, Op::Abs}}, {"Math.sqrt", {1, Op::Sqrt}},  {"Math.min", {2, Op::Min}},
    {"Math.max", {2, Op::Max}}, {"Math.clamp", {3, Op::Clamp}},
    {"Math.floor", {1, Op::Floor}}, {"Math.ceil", {1, Op::Ceil}},
    {"Math.atan2", {2, Op::Atan2}}, {"Math.lerp", {3, Op::Lerp}},
    {"Math.tan", {1, Op::Tan}}, {"Math.pow", {2, Op::Pow}},
    {"Vector3.length", {1, Op::VecLength}}, {"Vector3.normalize", {1, Op::VecNormalize}},
    {"Vector3.dot", {2, Op::VecDot}}, {"Vector3.cross", {2, Op::VecCross}}};
class Compiler {
    std::shared_ptr<Program> p = std::make_shared<Program>();
    Symbols globals = builtins, vars;
    Block *code{};
    Reference declare(Cursor &t, Symbols &table, const std::string &name, Type type, Vec3 val = {}) {
        if (table.contains(name))
            t.fail("Duplicate variable '" + name + "'");
        int slot = int(p->initial.size());
        p->initial.push_back(val);
        return table[name] = {slot, type};
    }
    Reference lookup(Cursor &t, const std::string &name) {
        if (vars.contains(name))
            return vars.at(name);
        if (name.size() > 2 && name[name.size() - 2] == '.') {
            auto base = name.substr(0, name.size() - 2);
            auto component = std::string("xyz").find(name.back());
            if (vars.contains(base) && vars.at(base).type == Vec && component != std::string::npos) {
                auto ref = vars.at(base);
                ref.part = int(component);
                ref.type = Num;
                return ref;
            }
        }
        t.fail("Unknown variable or property '" + name + "'");
    }
    Instruction &emitOp(Op op, const Cursor &t) {
        code->push_back({op, t.st.line});
        return code->back();
    }
    std::optional<Type> result;
    void call(Cursor &t, const std::string &name, int depth) {
        const auto &fn = p->functions.at(name);
        for (size_t i = 0; i < fn.parameters.size(); ++i) {
            if (i) t.expect(",");
            if (expr(t, 1, depth+1) != fn.parameters[i].second.type)
                t.fail("Wrong type for parameter " + fn.parameters[i].first);
        }
        t.expect(")");
        emitOp(Op::Call, t).text = name;
    }
    Type primary(Cursor &t, int depth) {
        if (depth > 64)
            t.fail("Expression too deeply nested");
        auto head = t.peek();
        if (head.empty())
            t.fail("Missing expression");
        if (t.take("(")) {
            auto type = expr(t, 1, depth + 1);
            t.expect(")");
            return type;
        }
        if (t.take("-") || t.take("not") || t.take("!")) {
            auto type = primary(t, depth + 1);
            if (type == Vec && head != "-")
                t.fail("Expected a number or condition");
            emitOp(head == "-" ? Op::Negate : Op::Not, t);
            return type;
        }
        if (std::isdigit(static_cast<unsigned char>(head.front())) || head.front() == '.' || head == "true" ||
            head == "false") {
            float n = t.number();
            emitOp(Op::Constant, t).value = Vec3(n);
            return Num;
        }
        auto name = t.next();
        if (!t.take("(")) {
            auto ref = lookup(t, name);
            emitOp(Op::Load, t).variable = ref;
            return ref.type;
        }
        if (name == "Input.getAxis" || name == "Input.getKey" || name == "Input.getKeyDown" || name == "Input.getKeyUp") {
            auto key = t.literal();
            t.expect(")");
            if (name == "Input.getAxis") {
                static const std::set<std::string> axes = {"Horizontal", "Vertical", "WASDHorizontal", "WASDVertical", "Mouse X", "Mouse Y"};
                if (!axes.contains(key))
                    t.fail("Unknown axis '" + key + "'");
            } else {
                for (auto &c : key)
                    c = char(std::toupper(static_cast<unsigned char>(c)));
                static const std::set<std::string> special = {"SPACE", "SHIFT", "LEFT", "RIGHT",
                                                              "UP", "DOWN", "ENTER", "CTRL", "ALT", "TAB", "BACKSPACE",
                                                              "MOUSELEFT", "MOUSERIGHT", "MOUSEMIDDLE"};
                if (!(key.size() == 1 && ((key[0] >= 'A' && key[0] <= 'Z') || (key[0] >= '0' && key[0] <= '9'))) && !special.contains(key))
                    t.fail("Unknown key '" + key + "'");
            }
            emitOp(name == "Input.getAxis"  ? Op::Axis
                   : name == "Input.getKey" ? Op::Key
                                            : name == "Input.getKeyUp" ? Op::Released : Op::Pressed,
                   t)
                .text = key;
            return Num;
        }
        if (name == "UI.clicked") {
            auto id=t.literal();
            t.expect(")");
            emitOp(Op::UiClicked,t).text=id;
            return Num;
        }
        if (name == "Scene.find" || name == "State.get") {
            auto key = t.literal();
            if (name == "State.get") {
                t.expect(",");
                if (expr(t, 1, depth+1) != Num) t.fail("Expected numeric key");
            }
            t.expect(")");
            emitOp(name == "Scene.find" ? Op::Find : Op::GetValue, t).text = key;
            return Num;
        }
        if (name == "Physics.raycast") {
            for (int i=0; i<4; ++i) {
                if (i) t.expect(",");
                if (expr(t, 1, depth+1) != (i < 2 ? Vec : Num))
                    t.fail("Expected origin, direction, distance and ignored object");
            }
            t.expect(")");
            emitOp(Op::Raycast,t);
            return Num;
        }
        if (p->functions.contains(name)) {
            auto type = p->functions.at(name).result;
            if (!type) t.fail("A void method has no result");
            call(t, name, depth);
            return *type;
        }
        if (!functions.contains(name))
            t.fail("Unknown function '" + name + "'");
        auto [count, op] = functions.at(name);
        bool vectorArguments = op == Op::VecLength || op == Op::VecNormalize || op == Op::VecDot || op == Op::VecCross;
        for (int i = 0; i < count; i++) {
            if (i)
                t.expect(",");
            if (expr(t, 1, depth + 1) != (vectorArguments ? Vec : Num))
                t.fail(vectorArguments ? "Expected Vector3 argument" : "Expected numeric argument");
        }
        t.expect(")");
        emitOp(op, t);
        return op == Op::WorldPosition || op == Op::WorldForward || op == Op::Vec || op == Op::VecNormalize || op == Op::VecCross ? Vec : Num;
    }
    Type combine(Cursor &t, Type a, Op op, Type b) {
        if (op == Op::Add || op == Op::Subtract) {
            if (a != b)
                t.fail("Addition and subtraction require matching types");
        } else if (op == Op::Multiply) {
            if (a == Vec && b == Vec)
                t.fail("Multiply a vector by a number");
        } else if (op == Op::Divide) {
            if (b != Num)
                t.fail("Divisor must be a number");
        } else if (a != Num || b != Num)
            t.fail("Expected numeric operands");
        emitOp(op, t);
        return (a == Vec || b == Vec) ? Vec : Num;
    }
    Type expr(Cursor &t, int min = 1, int depth = 0) {
        auto left = primary(t, depth);
        while (binary.contains(t.peek())) {
            auto op = binary.at(t.peek());
            if (op.precedence < min)
                break;
            t.next();
            auto right = expr(t, op.precedence + 1, depth + 1);
            left = combine(t, left, op.op, right);
        }
        return left;
    }
    void block(const std::vector<Statement> &lines) {
        auto outer = vars;
        for (size_t i = 0; i < lines.size(); i++) {
            Cursor t{lines[i]};
            bool loop = t.take("while");
            if (loop || t.take("if")) {
                size_t start = code->size();
                if (expr(t) != Num)
                    t.fail("Condition must be numeric");
                t.expect(":");
                t.end();
                size_t branch = code->size();
                emitOp(Op::BranchFalse, t);
                block(lines[i].body);
                if (loop)
                    emitOp(Op::Jump, t).target = start;
                if (!loop && i + 1 < lines.size() && lines[i + 1].tokens.front() == "else") {
                    auto skip = code->size();
                    emitOp(Op::Jump, t);
                    (*code)[branch].target = code->size();
                    Cursor alt{lines[++i]};
                    alt.expect("else");
                    alt.expect(":");
                    alt.end();
                    block(lines[i].body);
                    (*code)[skip].target = code->size();
                } else
                    (*code)[branch].target = code->size();
                continue;
            }
            if (t.take("return")) {
                if (result && expr(t) != *result) t.fail("Wrong return type");
                emitOp(result ? Op::ReturnValue : Op::Return, t);
            } else if (p->functions.contains(t.peek()) && t.i+1 < t.st.tokens.size() && t.st.tokens[t.i+1]=="(") {
                auto name = t.next();
                if (p->functions.at(name).result) t.fail("Use the function result in an expression");
                t.expect("(");
                call(t, name, 0);
            } else if (t.take("pass")) {
            } else if (t.peek()=="Audio.play" || t.peek()=="Audio.stop") {
                const bool play=t.next()=="Audio.play";
                t.expect("(");
                t.expect(")");
                emitOp(play ? Op::PlayAudio : Op::StopAudio,t);
            } else if (t.take("Input.capture")) {
                t.expect("(");
                if (expr(t) != Num) t.fail("Expected a boolean");
                t.expect(")");
                emitOp(Op::Capture, t);
            } else if (t.peek()=="UI.show" || t.peek()=="UI.progress" || t.peek()=="UI.text") {
                auto method=t.next();
                t.expect("(");
                auto id=t.literal();
                t.expect(",");
                if (method=="UI.text") {
                    auto caption=t.literal();
                    bool formatted=t.take(",");
                    if (formatted && expr(t)!=Num) t.fail("Expected numeric text value");
                    t.expect(")");
                    auto &instruction=emitOp(Op::UiText,t);
                    instruction.text=id+'\0'+caption;
                    instruction.target=formatted;
                } else {
                    if (expr(t)!=Num) t.fail("Expected numeric argument");
                    t.expect(")");
                    emitOp(method=="UI.show" ? Op::UiShow : Op::UiProgress,t).text=id;
                }
            } else if (t.peek()=="State.set" || t.peek()=="HUD.text") {
                bool hud=t.next()=="HUD.text";
                t.expect("(");
                auto key=t.literal();
                for(int j=0;j<(hud?5:2);++j){
                    t.expect(",");
                    if(expr(t)!=(j==3?Vec:Num)) t.fail("Invalid argument type");
                }
                t.expect(")");
                emitOp(hud?Op::Hud:Op::SetValue,t).text=key;
            } else if (t.take("Debug.log")) {
                t.expect("(");
                if (t.quoted()) {
                    auto text = t.literal();
                    emitOp(Op::Text, t).text = text;
                } else {
                    auto type = expr(t);
                    emitOp(type == Vec ? Op::PrintVec : Op::Print, t);
                }
                t.expect(")");
            } else if (t.peek() == "float" || t.peek() == "bool" || t.peek() == "Vector3" ||
                       t.peek() == "var") {
                auto type = t.next();
                auto name = t.name();
                t.expect("=");
                auto value = expr(t);
                if (type != "var" && value != (type == "Vector3" ? Vec : Num))
                    t.fail("Initializer does not match " + type);
                auto ref = declare(t, vars, name, value);
                emitOp(Op::Store, t).variable = ref;
            } else {
                auto name = t.next();
                auto ref = lookup(t, name);
                if (ref.slot == IsCharacter || ref.slot == Grounded || ref.slot == ContactOther || ref.slot == Elapsed || ref.slot == Delta || ref.slot == Forward || ref.slot == Right ||
                    ref.slot == Up || ref.slot == MouseX || ref.slot == MouseY || (ref.slot <= HasMesh && ref.slot >= HasSpin))
                    t.fail("Read-only property");
                auto assign = t.next();
                if (assign != "=" && assign != "+=" && assign != "-=" && assign != "*=" && assign != "/=")
                    t.fail("Expected an assignment");
                if (assign != "=")
                    emitOp(Op::Load, t).variable = ref;
                auto value = expr(t);
                if (assign != "=")
                    value = combine(t, ref.type, binary.at(assign.substr(0, 1)).op, value);
                if (value != ref.type)
                    t.fail("Assignment type mismatch for " + name);
                emitOp(Op::Store, t).variable = ref;
            }
            t.end();
        }
        vars = std::move(outer);
    }
    void field(const Statement &st) {
        Cursor t{st};
        bool visible = t.take("public");
        if (!visible)
            t.take("private");
        auto type = t.next();
        if (type != "float" && type != "bool" && type != "Vector3")
            t.fail("Expected float, bool or Vector3 field");
        auto name = t.name();
        Vec3 value{};
        if (t.take("=")) {
            if (type == "Vector3") {
                t.expect("Vector3");
                t.expect("(");
                value.x = t.number();
                t.expect(",");
                value.y = t.number();
                t.expect(",");
                value.z = t.number();
                t.expect(")");
            } else
                value = Vec3(t.number());
        }
        t.end();
        auto ref = declare(t, globals, name, type == "Vector3" ? Vec : Num, value);
        if (visible) {
            if (type != "float")
                t.fail("Inspector fields must be public float");
            p->exposed[name] = value.x;
            p->overrides[name] = ref.slot;
        }
    }
    static Type dataType(Cursor &t, const std::string &word) {
        if (word == "Vector3") return Vec;
        if (word == "bool" || word == "float") return Num;
        t.fail("Expected float, bool or Vector3");
    }
    // Register signatures before compiling bodies so declaration order is irrelevant.
    void method(const Statement &st, bool signature) {
        vars = globals;
        Cursor t{st};
        bool event = t.take("override");
        if (!event) t.take("private");
        auto type = t.next(), name = t.name();
        static const std::set<std::string> events = {"start", "awake", "onEnable", "onDisable",
            "onDestroy", "update", "lateUpdate", "fixedUpdate"};
        result.reset();
        if (events.contains(name) || contactEvent(name)) {
            if (signature) return;
            if (type != "void") t.fail("Lifecycle events return void");
            if (p->events.contains(name)) t.fail("Duplicate handler '" + name + "'");
            t.expect("(");
            if (!t.take(")")) {
                if (name != "update" && name != "fixedUpdate" && name != "lateUpdate")
                    t.fail("This event takes no parameters");
                t.expect("float");
                auto arg = t.name();
                if (vars.contains(arg)) t.fail("Parameter conflicts with field '" + arg + "'");
                vars[arg] = {Delta};
                t.expect(")");
            }
            t.expect(":");
            t.end();
            code = &p->events[name];
        } else {
            if (event) t.fail("Unsupported lifecycle event '" + name + "'");
            if (signature) {
                if (p->functions.contains(name) || functions.contains(name) || globals.contains(name))
                    t.fail("Duplicate method " + name);
                auto &fn = p->functions[name];
                if (type != "void") fn.result = dataType(t, type);
                t.expect("(");
                if (!t.take(")")) {
                    do {
                        auto kind = dataType(t, t.next());
                        auto arg = t.name();
                        fn.parameters.emplace_back(arg, declare(t, vars, arg, kind));
                    } while (t.take(","));
                    t.expect(")");
                }
                t.expect(":");
                t.end();
                return;
            }
            auto &fn = p->functions.at(name);
            for (auto &[key, ref] : fn.parameters) vars[key] = ref;
            code = &fn.body;
            result = fn.result;
            if (result && st.body.back().tokens.front() != "return")
                t.fail("End this function with a return value");
        }
        block(st.body);
    }

  public:
    Code build(const std::vector<Statement> &lines) {
        bool haveClass = false;
        for (auto &st : lines) {
            Cursor t{st};
            if (!haveClass && t.take("import")) {
                auto name = t.next();
                if (name != "dov.engine" && name != "dov.input" && name != "dov.math")
                    t.fail("Unknown module '" + name + "'");
                t.end();
                continue;
            }
            if (haveClass)
                t.fail("One Behaviour class per file");
            t.expect("class");
            t.name();
            t.expect("extends");
            t.expect("Behaviour");
            t.expect(":");
            t.end();
            haveClass = true;
            for (auto &child : st.body)
                if (child.body.empty())
                    field(child);
            for (bool signature : {true, false})
                for (auto &child : st.body)
                    if (!child.body.empty())
                        method(child, signature);
        }
        if (!haveClass || p->events.empty())
            throw Diagnostic(1, "Define a Behaviour class with a lifecycle method");
        return p;
    }
};
} // namespace
std::vector<std::string> completions() {
    std::vector<std::string> names{"Input.getAxis", "Input.getKey", "Input.getKeyDown", "Input.getKeyUp",
        "Scene.find", "Physics.raycast", "State.get", "State.set", "Input.capture", "Audio.play", "Audio.stop", "UI.clicked", "UI.show", "UI.text", "UI.progress", "HUD.text", "Debug.log",
        "float", "bool", "private", "public", "override", "return", "while", "else", "class", "extends", "Behaviour",
        "start", "update", "fixedUpdate", "lateUpdate", "awake", "onEnable", "onDisable", "onDestroy"};
    for (const auto &group : contactEvents)
        for (auto event : group)
            names.emplace_back(event);
    for (auto &[name, ref] : builtins) names.push_back(name);
    for (auto &[name, fn] : functions) names.push_back(name);
    return names;
}
Code compile(std::string_view text) {
    return Compiler().build(parse(text));
}
const std::map<std::string, float> &fields(const Code &code) {
    return code->exposed;
}
} // namespace Dov::Script
