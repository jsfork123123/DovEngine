#include <DovEngine/Scene.hpp>
#include <iostream>
using namespace Dov;
#define CHECK(x)                                                                                             \
    if (!(x))                                                                                                \
    throw std::runtime_error(#x)
int main() {
    auto s = Scene::demo();
    CHECK(s.camera().has_value());
    auto data = s.serialize();
    CHECK(Scene::parse(data).serialize() == data);
    auto p = s.create("Parent");
    auto c = s.create("Child", "Cube");
    s.reparent(c, p);
    s.at(p).transform.position.y = 2;
    s.at(c).transform.position.y = 3;
    CHECK(s.world(c)[3].y == 5);
    bool rejected = false;
    try {
        s.reparent(p, c);
    } catch (...) {
        rejected = true;
    }
    CHECK(rejected);
    s.at(p).active = false;
    CHECK(!s.enabled(c));
    auto d = s.duplicate(p);
    CHECK(d != p);
    s.erase(p);
    CHECK(!s.contains(c));
    CHECK(s.contains(d));
    s.erase(d);
    CHECK(s.serialize() == data);
    auto sim = s;
    sim.tick(1);
    CHECK(sim.serialize() != data);
    CHECK(s.serialize() == data);
    auto file = fs::temp_directory_path() / (uuid() + ".dovscene");
    write(file, "before");
    write(file, data);
    CHECK(read(file) == data);
    fs::remove(file);
    std::cout << "core ok\n";
}
