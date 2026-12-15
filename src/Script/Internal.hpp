#pragma once
#include <DovEngine/Script.hpp>
namespace Dov::Script {
inline constexpr const char *contactEvents[][3] = {
    {"onCollisionEnter", "onCollisionStay", "onCollisionExit"},
    {"onTriggerEnter", "onTriggerStay", "onTriggerExit"}
};
inline bool contactEvent(std::string_view name) {
    for (const auto &group : contactEvents)
        for (auto event : group)
            if (name == event) return true;
    return false;
}
enum class Type { Number, Vector };
enum class Op {
    Constant,
    Load,
    Store,
    Jump,
    BranchFalse,
    Return, Call, ReturnValue,
    Vec,
    Add,
    Subtract,
    Multiply,
    Divide,
    Negate,
    Less,
    Greater,
    LessEq,
    GreaterEq,
    Equal,
    Different,
    And,
    Or,
    Not,
    Sin,
    Cos,
    Abs,
    Sqrt,
    Min,
    Max,
    Clamp,
    Axis,
    Key,
    Pressed,
    Released,
    Floor,
    Ceil,
    Atan2,
    Lerp,
    Tan,
    Pow,
    VecLength,
    VecNormalize,
    VecDot,
    VecCross,
    Text,
    Print,
    Raycast, Random, Find, Self, WorldPosition, WorldForward, GetValue, SetValue, Hud, Capture,
    PlayAudio, StopAudio,
    UiClicked, UiShow, UiText, UiProgress,
    PrintVec
};
enum Builtin {
    Position = -1,
    Rotation = -2,
    Scale = -3,
    Color = -4,
    Hour = -5,
    Clouds = -6,
    Elapsed = -7,
    Delta = -8,
    LightPower = -9,
    Roughness = -10, Metallic = -11, LightShadows = -12,
    CameraFov = -13, CameraNear = -14, CameraFar = -15, CameraSize = -16,
    CameraOrtho = -17, CameraSky = -18, ObjectActive = -19, ObjectLayer = -20,
    LightColor = -21, CameraColor = -22, SpinSpeed = -23,
    Forward = -24, Right = -25, Up = -26,
    MouseX = -27, MouseY = -28,
    HasMesh = -29, HasCamera = -30, HasLight = -31, HasSpin = -32,
    LightType=-33, LightRange=-34, LightInner=-35, LightOuter=-36, Ambient=-37, EnvironmentPower=-38,
    Wind=-39,Haze=-40,Fog=-41,FogBase=-42,FogHeight=-43,FogFalloff=-44,SyncSun=-45,
    MotionVelocity=-46, MotionAcceleration=-47, MotionMass=-48, UseGravity=-49, Gravity=-50, MotionForce=-51, MotionImpulse=-52, Friction=-53, AngularVelocity=-54, Torque=-55, Grounded=-56, ContactOther=-57, IsCharacter=-58, AudioVolume=-59, ConstantForce=-60, AmbientColor=-61, AmbientIntensity=-62, FogRadius=-63, FogDensity=-64, LodDistance=-65
};
struct Reference {
    int slot = 0;
    Type type = Type::Number;
    int part = -1;
};
struct Instruction {
    Op op;
    int line;
    Reference variable{};
    Vec3 value{};
    std::string text;
    size_t target = 0;
};
using Block = std::vector<Instruction>;
struct Function {
    std::optional<Type> result;
    std::vector<std::pair<std::string, Reference>> parameters;
    Block body;
};
struct Program {
    std::map<std::string, Function> functions;
    std::map<std::string, Block> events;
    std::map<std::string, float> exposed;
    std::map<std::string, int> overrides;
    std::vector<Vec3> initial;
};
struct Statement {
    int line;
    std::vector<std::string> tokens;
    std::vector<Statement> body;
};
std::vector<Statement> parse(std::string_view text);
} // namespace Dov::Script
