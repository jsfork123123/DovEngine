#include <DovEngine/Script.hpp>
#include <iostream>
using namespace Dov;
static void check(bool b, const char *why) {
    if (!b)
        throw std::runtime_error(why);
}
int main() {
    auto root = fs::temp_directory_path() / uuid();
    auto src = R"(import dov.engine
import dov.input

class Runner extends Behaviour:
    public float speed = 5
    private float count = 0

    override void start():
        while count < 3:
            count += 1
        transform.position.y = count
        Debug.log("Started")

    override void update(float deltaTime):
        float horizontal = Input.getAxis("Horizontal")
        float vertical = Input.getAxis("Vertical")
        Vector3 movement = Vector3(
            horizontal,
            0,
            -vertical
        )
        transform.position += movement * speed * deltaTime
        if Input.getKeyDown("Space"):
            transform.rotation.y += 15
        else:
            transform.rotation.x += 1
        sky.hour = 24 + Math.clamp(1.0 + 2.0 * 3, 0, 10)
        sky.clouds = Math.abs(Math.sin(0))
        renderer.color = Vector3(1, 0.1, 0.2)

    override void onDestroy():
        Debug.log("Done")
)";
    write(root / "Runner.dovscript", src);
    auto code = Script::compile(src);
    check(Script::fields(code).at("speed") == 5, "public");
    Scene s;
    auto camera = s.create("cam", "Camera");
    auto a = s.create("A", "Cube");
    s.scripts[a] = {{"Runner.dovscript", {{"speed", 10}}}};
    auto b = s.duplicate(a);
    s.scripts[b][0].values.clear();
    auto snapshot = s.serialize();
    s = Scene::parse(snapshot);
    check(snapshot == s.serialize(), "roundtrip");
    std::vector<std::string> messages;
    setLogSink([&](auto m) { messages.push_back(m); });
    Script::World w;
    w.start(s, root);
    check(w.errors() == 0 && s.at(a).transform.position.y == 3, "start");
    w.advance(s, .1f, {"D", "W", "SPACE"});
    w.advance(s, .1f, {"D", "SPACE"});
    check(s.at(a).transform.position == Vec3(2, 3, -1) && s.at(b).transform.position.x == 1,
          "input/overrides");
    check(s.at(a).transform.rotation == Vec3(1, 15, 0), "edge");
    check(s.cameras[camera].hour == 7 && s.cameras[camera].clouds == 0 && s.meshes[a].albedo.x == 1,
          "bindings");
    s.at(b).active = false;
    w.advance(s, .1f, {"D"});
    check(s.at(b).transform.position.x == 1, "inactive");
    w.stop(s);
    check(messages.size() == 4, "lifecycle");
    setLogSink({});
    try {
        Script::compile("class X extends Behaviour:\n    void start():\n        transform.position = 2");
        return 2;
    } catch (Script::Diagnostic &e) {
        check(e.line == 3, "line");
    }
    try {
        Script::location(root, "../bad.dovscript");
        return 3;
    } catch (const std::runtime_error &) {
    }
    s = Scene::parse(snapshot);
    write(root / "Bad.dovscript",
          "class Bad extends Behaviour:\n    void update():\n        while true:\n            pass");
    s.scripts[b][0].file = "Bad.dovscript";
    w.start(s, root);
    w.advance(s, .1f, {"A"});
    w.advance(s, .1f, {"A"});
    check(w.errors() == 1 && s.at(a).transform.position.x == -2, "isolate runaway");
    s.scripts[b][0].file = "Missing.dovscript";
    w.start(s, root);
    check(w.errors() == 1, "missing file");
    {
        Scene multi;
        auto object = multi.create("Camera with two scripts", "Camera");
        multi.meshes[object] = {};
        multi.lights[object] = {};
        multi.spins[object].degrees = Vec3(0);
        write(root / "Look.dovscript", R"(class Look extends Behaviour:
    public float sensitivity = 2
    override void update(float deltaTime):
        transform.rotation.y += Input.getAxis("Mouse X") * sensitivity
        transform.rotation.x += Input.mouseY
        camera.fov = Math.lerp(40, 80, 0.5)
        camera.skybox = false
        camera.background = Vector3(0.1, 0.2, 0.3)
        light.color = Vector3(1, 0.5, 0)
        light.shadows = true
        light.type = 2
        light.range = 12
        light.innerAngle = light.range + 1
        light.outerAngle = 30
        sky.ambient = Vector3(0, 0.3, 0)
        sky.environmentPower = 3
        sky.wind = 0.5
        sky.syncSun = true
        sky.haze = 2
        sky.fog = sky.wind
        renderer.roughness = 0.25
        renderer.metallic = 0.75
        spin.degrees = Vector3(0, 0, 0)
        gameObject.layer = 3
        if Input.getKeyUp("1"):
            camera.fov = 70
)");
        write(root / "Move2.dovscript", R"(class Move2 extends Behaviour:
    public float speed = 4
    override void update(float deltaTime):
        float x = Input.getAxis("WASDHorizontal")
        float z = Input.getAxis("WASDVertical")
        Vector3 movement = Vector3(x, 0, -z)
        if Vector3.length(movement) > 0:
            transform.position += Vector3.normalize(movement) * speed * deltaTime
        if gameObject.hasCamera and gameObject.hasRenderer:
            renderer.color = Vector3(1, 0, 0)
)");
        multi.scripts[object] = {{"Look.dovscript", {{"sensitivity", 3}}}, {"Move2.dovscript", {{"speed", 8}}}};
        auto multiSnapshot = multi.serialize();
        multi = Scene::parse(multiSnapshot);
        check(multi.scripts.at(object).size() == 2 && multi.serialize() == multiSnapshot, "multi-script roundtrip");
        auto copy = multi.duplicate(object);
        check(multi.scripts.at(copy).size() == 2, "multi-script duplicate");
        multi.erase(copy);
        w.start(multi, root);
        w.advance(multi, .125f, {"D", "1"}, glm::vec2(2, 3));
        check(w.errors() == 0 && multi.at(object).transform.position.x == 1 &&
              multi.at(object).transform.rotation == Vec3(3, 6, 0), "multiple scripts and mouse input");
        check(multi.cameras.at(object).fov == 60 && !multi.cameras.at(object).skybox &&
              multi.lights.at(object).type==2 && multi.lights.at(object).inner==13 &&
              multi.lights.at(object).outer==30 && multi.air.sync && multi.air.haze==2 && multi.air.fog==.5f && multi.environmentPower==3 && multi.ambient.x==0 &&
              multi.lights.at(object).shadows && multi.meshes.at(object).metallic == .75f &&
              multi.at(object).layer == 3 && multi.meshes.at(object).albedo.x == 1, "component properties");
        multi.scripts.at(object)[1].enabled = false;
        w.advance(multi, .125f, {"D", "LEFT"});
        check(w.errors() == 0 && multi.cameras.at(object).fov == 70 &&
              multi.at(object).transform.position.x == 1, "disable one attachment and key release");
        w.stop(multi);
        // A failing script must not stop another attachment on the very same object.
        multi.scripts[object] = {{"Bad.dovscript"}, {"Move2.dovscript"}};
        w.start(multi, root);
        w.advance(multi, .25f, {"D"});
        check(w.errors() == 1 && multi.at(object).transform.position.x == 2, "isolate sibling script failure");
        w.stop(multi);
    }
    auto starter = Script::compile(Script::starter("Move"));
    check(Script::fields(starter).contains("turn"), "starter");
    fs::remove_all(root);
    std::cout << "Script VM OK\n";
}
