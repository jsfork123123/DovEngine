#include <DovEngine/Assets.hpp>
#include <DovEngine/GameUI.hpp>
#include <DovEngine/Project.hpp>
#include <DovEngine/RHI.hpp>
#include <DovEngine/Script.hpp>
#include <QImage>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <iostream>

using namespace Dov;
static void check(bool passed, const char *label) {
    if (!passed)
        throw std::runtime_error(label);
}

int main(int argc, char **argv) try {
    auto root = argc > 1 ? utf8Path(argv[1]) : fs::temp_directory_path() / uuid();
    auto project = Project::create(root, "GameUiLab", "Game UI Lab");
    auto scene = project.load();
    auto serialized = scene.serialize();
    check(Scene::parse(serialized).serialize() == serialized, "canvas scene roundtrip");
    auto invalid = scene;
    invalid.canvas.widgets.push_back(invalid.canvas.widgets.front());
    bool rejected = false;
    try {
        Scene::parse(invalid.serialize());
    } catch (const std::exception &) {
        rejected = true;
    }
    check(rejected, "duplicate widget ID was accepted");
    Script::World world;
    world.start(scene, project.root() / "Assets/Scripts");
    check(!world.errors() && GameUI::modal(scene), "modal group opens on start");
    auto rect = [&](std::string id, float aspect) {
        auto w = std::ranges::find(scene.canvas.widgets, id, &GameWidget::id);
        check(w != scene.canvas.widgets.end(), "missing test widget");
        return GameUI::bounds(scene.canvas, *w, aspect);
    };
    float narrow = 9.f / 16, wide = 21.f / 9;
    for (float aspect : {narrow, 4.f / 3, 16.f / 9, wide}) {
        auto r = rect("start", aspect);
        check(r.min.x >= 0 && r.min.y >= 0 && r.max.x <= 1 && r.max.y <= 1,
              "button outside responsive canvas");
        auto center = (r.min + r.max) * .5f;
        GameUI::pointer(scene, GameUI::Pointer::Press, center, aspect);
        GameUI::pointer(scene, GameUI::Pointer::Release, {.99f, .02f}, aspect);
        check(scene.ui.clicks.empty(), "released outside still triggered");
        GameUI::pointer(scene, GameUI::Pointer::Move, center, aspect);
        check(scene.ui.hovered == "start", "hit test differs across resolutions");
    }
    GameUI::pointer(scene, GameUI::Pointer::Cancel, {}, wide);
    check(GameUI::keyboard(scene, false), "menu focus");
    check(GameUI::keyboard(scene, false), "menu next focus");
    check(GameUI::keyboard(scene, true), "menu enter");
    world.advance(scene, 1.f / 60);
    check(scene.ui.text.at("status") == "TAB MOVE / ENTER SELECT" && scene.ui.clicks.empty(),
          "keyboard click event lifetime");
    auto r = rect("start", wide);
    auto point = (r.min + r.max) * .5f;
    GameUI::pointer(scene, GameUI::Pointer::Press, point, wide);
    GameUI::pointer(scene, GameUI::Pointer::Release, point, wide);
    world.advance(scene, .1f);
    check(scene.ui.progress.at("bar") > 0 && scene.ui.progress.at("bar") < 1, "progress display script");
    for (int i = 0; i < 20; ++i)
        world.advance(scene, .1f);
    check(!world.errors() && !GameUI::modal(scene) && !scene.ui.groups.at("menu"), "menu transition");
    auto reopen = rect("reopen", narrow);
    auto reopenPoint = (reopen.min + reopen.max) * .5f;
    GameUI::pointer(scene, GameUI::Pointer::Press, reopenPoint, narrow);
    GameUI::pointer(scene, GameUI::Pointer::Release, reopenPoint, narrow);
    world.advance(scene, 1.f / 60);
    check(!world.errors() && GameUI::modal(scene), "open menu again");
    world.stop(scene);
    check(scene.ui.progress.empty() && scene.ui.clicks.empty() &&
              nlohmann::json::parse(scene.serialize()).at("canvas") ==
                  nlohmann::json::parse(serialized).at("canvas"),
          "runtime UI state leaked into scene");
    if (argc > 1)
        return 0;
    Assets::use(project.root() / "Assets");
    auto renderer = Dov::renderer();
    auto camera = *scene.camera();
    world.start(scene, project.root() / "Assets/Scripts");
    for (auto [width, height] : {std::pair{960, 540}, std::pair{420, 745}}) {
        auto aspect = float(width) / height;
        auto frame = compose(scene, scene.cameras.at(camera), scene.world(camera), aspect, false, true);
        check(frame.canvasVertices > 30, "canvas geometry missing");
        auto sceneView =
            compose(scene, scene.cameras.at(camera), scene.world(camera), aspect, false, true, {}, 0, false);
        check(sceneView.canvasVertices == 0, "canvas leaks into Scene view");
        auto &plain = renderer->render(sceneView, width, height);
        auto p = rect("start", aspect);
        auto mid = (p.min + p.max) * .5f + glm::vec2(.02f, 0);
        auto at = (size_t(mid.y * height) * width + size_t(mid.x * width)) * 4;
        auto background = plain.pixels[at + 2];
        auto &visible = renderer->render(frame, width, height);
        check(visible.pixels[at + 2] != background, "canvas not drawn in runtime renderer");
        auto filename = width > height ? "GameUI-landscape.png" : "GameUI-portrait.png";
        QImage screenshot(visible.pixels.data(), width, height, QImage::Format_RGBA8888);
        check(screenshot.save(filename), "canvas screenshot");
    }
    fs::remove_all(root);
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
