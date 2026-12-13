#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <cmath>
#include <iostream>
using namespace Dov;
static void check(bool valid, const char *why) {
    if (!valid)
        throw std::runtime_error(why);
}
static bool near(Vec3 a, Vec3 b) {
    return glm::length(a - b) < 1.e-4f;
}
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    Scene s;
    Camera cam;
    cam.skybox = false;
    const auto view = glm::translate(Mat4(1), Vec3(0, 0, 3));
    auto sphere = s.create("Sphere", "Sphere");
    s.at(sphere).transform.scale = {2, 1, .5f};
    const auto frame = compose(s, cam, view, 1);
    check(!frame.vertices.empty(), "sphere visible");
    for (const auto &v : frame.vertices) {
        const Vec3 local = v.position / Vec3(2, 1, .5f);
        const Vec3 expected = glm::normalize(local / Vec3(2, 1, .5f));
        check(near(v.normal, expected), "smooth sphere normal with nonuniform scale");
    }
    s.erase(sphere);
    auto cube = s.create("Cube", "Cube");
    const auto hard = compose(s, cam, view, 1);
    check(hard.vertices.size() == 36, "cube geometry");
    for (size_t i = 0; i < hard.vertices.size(); i += 3) {
        check(near(hard.vertices[i].normal, hard.vertices[i+1].normal) &&
              near(hard.vertices[i].normal, hard.vertices[i+2].normal), "flat cube face");
    }
    s.erase(cube);
    auto cylinder = s.create("Cylinder", "Cylinder");
    auto cyl = compose(s, cam, view, 1);
    check(!cyl.vertices.empty(), "cylinder geometry");
    for (const auto &v : cyl.vertices) {
        const auto n = glm::abs(v.normal);
        if (n.y > .99f)
            check(std::abs(v.position.y) > .49f, "flat cylinder cap");
        else
            check(near(v.normal, glm::normalize(Vec3(v.position.x, 0, v.position.z))), "smooth cylinder side");
    }
    s.erase(cylinder);
    auto root = fs::temp_directory_path() / uuid();
    Assets::use(root);
    const auto file = Assets::importFile(fs::path(argv[1]) / "smooth_normals.obj", false);
    const auto &asset = Assets::model(file);
    check(asset.normals.size() == 1, "imported normals count");
    auto model = s.create("Model", "model:" + file);
    const auto imported = compose(s, cam, view, 1);
    check(imported.vertices.size() == 3, "imported triangle");
    bool varied = false;
    for (const auto &v : imported.vertices) {
        bool found = false;
        for (size_t k = 0; k < 3; ++k)
            if (near(v.position, asset.triangles[0][k]) && near(v.normal, asset.normals[0][k]) &&
                std::abs(glm::length(v.normal) - 1.f) < 1.e-4f)
                found = true;
        check(found, "authored normal preserved");
        varied = varied || !near(v.normal, imported.vertices.front().normal);
    }
    check(varied, "distinct authored normals");
    Assets::use(root);
    fs::remove_all(root);
    std::cout << "Smooth geometry tests passed\n";
}
