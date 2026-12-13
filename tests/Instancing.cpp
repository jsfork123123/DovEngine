#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <iostream>

using namespace Dov;
static void check(bool valid, const char *why) {
    if (!valid)
        throw std::runtime_error(why);
}
int main() {
    auto r = renderer();
    Scene s;
    Camera cam;
    cam.skybox = false;
    Mat4 world = glm::translate(Mat4(1), Vec3(0, 0, 5));
    for (int i = -2; i <= 2; ++i) {
        auto id = s.create("Object", "Cube");
        s.at(id).transform = {{float(i), 0, 0}, {22, 18, 0}, {.52f, .8f, .55f}};
        s.meshes[id].albedo = {.8f, .15f * (3 + i), .35f};
    }
    auto hidden = s.create("Outside", "Cube");
    s.at(hidden).transform.position.x = 100;
    auto build = [&] { return compose(s, cam, world, 1, false, true); };
    auto frame = build();
    check(frame.batches.size() == 1 && frame.batches.front().instances.size() == 5 && frame.culled == 1,
          "Instance culling");
    check(frame.batches.front().mesh->vertices.size() == 24 && frame.triangles() == 60, "Index reuse");
    auto reference = r->render(compose(s, cam, world, 1), 256, 256).pixels;
    auto candidate = r->render(frame, 256, 256).pixels;
    size_t differences = 0;
    for (size_t i = 0; i < reference.size(); i++)
        differences += std::abs(reference[i] - candidate[i]) > 2;
    check(differences < 80, "Instancing changed image");
    auto before = r->counters();
    s.objects.front().transform.position.y += 1;
    auto moved = r->render(build(), 256, 256).pixels;
    check(moved != candidate, "Transform not refreshed");
    auto after = r->counters();
    check(before.uploads == 1 && after.uploads == 1 && after.drawCalls == 1, "Mesh cache or batching");
    check(after.uploadedBytes - before.uploadedBytes <= sizeof(Instance) * 6, "Unchanged geometry upload");
    Assets::use(fs::current_path());
    r->render(build(), 256, 256);
    check(r->counters().uploads == 2, "Stale mesh after asset refresh");
    std::cout << "5 visible cubes, 1 indexed draw, 1 initial mesh upload, "
              << after.uploadedBytes - before.uploadedBytes << " update bytes, " << differences
              << " differing channels\n";
}
