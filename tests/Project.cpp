#include <DovEngine/Project.hpp>
#include <iostream>
using namespace Dov;
int main(int argc, char **argv) {
    auto root = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / uuid();
    for (auto type : {"Sky Pilot", "Core Demo", "Beacon Island", "Empty 2D", "Empty 3D"}) {
        std::string name = type;
        std::erase(name, ' ');
        auto p = Project::create(root, name, type);
        auto s = Project::open(p.file).load();
        if (!s.camera() || s.serialize() != read(p.mainScene()))
            return 1;
        if (argc == 1) {
            auto q = p.duplicate(root, name + "Copy");
            if (q.load().serialize() != s.serialize())
                return 2;
            q.name = "Hello";
            q.save();
            if (Project::open(q.file).name != "Hello")
                return 3;
            try {
                Project::create(root, name, type);
                return 4;
            } catch (std::exception &) {
            }
        }
    }
    if (argc == 1)
        fs::remove_all(root);
}
