#include <DovEngine/AssetIdentity.hpp>
#include <DovEngine/Assets.hpp>
using namespace Dov;
int main(int argc, char **argv) {
    auto root = fs::temp_directory_path() / uuid(), src = fs::path(argv[1]);
    Assets::use(root);
    auto name = Assets::importFile(src / "peak.obj", false);
    auto tex = Assets::importFile(src / "stripes.ppm", true);
    Assets::use(root);
    auto &m = Assets::model(name);
    if (m.triangles.size() != 1 || m.triangles[0][0].x != -.5f || m.uv[0][2].y != 0)
        return 1;
    auto &t = Assets::texture(tex);
    if (t.width != 2 || t.rgba.at(0) != 0xff0000ff || t.rgba.at(1) != 0xff00ff00)
        return 2;
    Assets::material(root / "test.dovmat", {.25, .5, 1}, tex);
    auto [color, file] = Assets::material(root / "test.dovmat");
    if (color.y != .5f || file != tex)
        return 3;
    try {
        Assets::model("../foo.obj");
        return 4;
    } catch (std::exception &) {
    }
    auto textures = root / "Textures";
    auto subfolder = textures / "UI";
    fs::create_directory(subfolder);
    auto old = textures / tex;
    auto renamed = subfolder / "New Name.ppm";
    auto id = AssetIdentity::reference(textures, old);
    AssetIdentity::move(textures, old, renamed);
    Assets::use(root);
    if (AssetIdentity::resolve(textures, id) != renamed || AssetIdentity::resolve(textures, tex) != renamed ||
        Assets::texture(id).rgba.front() != 0xff0000ff)
        return 5;
    auto second = textures / "Another.ppm";
    AssetIdentity::move(textures, renamed, second);
    AssetIdentity::invalidate();
    if (AssetIdentity::resolve(textures, id) != second || AssetIdentity::resolve(textures, tex) != second ||
        AssetIdentity::resolve(textures, "UI\\New Name.ppm") != second)
        return 6;
    auto copied = textures / "Copied.ppm";
    fs::copy_file(second, copied);
    if (AssetIdentity::reference(textures, copied) == id)
        return 7;
    fs::remove_all(root);
}
