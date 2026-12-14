#include <DovEngine/Script.hpp>
using namespace Dov;
int main(int argc, char **argv) {
    if (argc > 1) {
        for (int i = 1; i < argc; i++)
            Script::compile(read(argv[i]));
        return 0;
    }
    auto root = fs::temp_directory_path() / uuid();
    Scene s;
    auto id = s.create("Object");
    s.scripts[id] = {{"Test.dovscript", {}}};
    auto test = [&](std::string code) {
        write(root / "Test.dovscript", code);
        Script::World w;
        w.start(s, root);
        return w.errors();
    };
    if (test(R"(class Test extends Behaviour:
    override void start():
        move(twice(3) + twice(2))
    private void move(float amount):
        transform.position = offset(Vector3(1, 0, 0), amount)
    Vector3 offset(Vector3 dir, float distance):
        return dir * distance
    float twice(float n):
        if n < 0:
            return 0
        return n * 2
)") || s.at(id).transform.position.x != 10)
        return 1;
    if (!test(R"(class Test extends Behaviour:
    void start():
        loop()
    void loop():
        loop()
)"))
        return 2;
    if (!test(R"(class Test extends Behaviour:
    void start():
        pass
    float value():
        return Vector3(1, 1, 1)
)"))
        return 3;
    fs::remove_all(root);
}
