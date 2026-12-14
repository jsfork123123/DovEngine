#include <DovEngine/Scene.hpp>

namespace Dov {
Scene uiLab() {
    Scene scene;
    auto camera = scene.create("Camera", "Camera");
    scene.at(camera).transform = {{5, 3.8, 7}, {-23, 30, 0}};
    scene.cameras[camera].skybox = false;
    scene.cameras[camera].background = {.08f, .12f, .19f};
    auto sun = scene.create("Key", "Light");
    scene.at(sun).transform.rotation = {-55, -25, 0};
    auto cube = scene.create("Preview cube", "Cube");
    scene.meshes[cube].albedo = {.25f, .54f, .80f};
    scene.spins[cube].degrees = {18, 46, 12};
    auto controller = scene.create("Canvas controller");
    scene.scripts[controller].push_back({"UiLab.dovscript"});
    scene.canvas.modalGroup = "menu";
    scene.canvas.portraitReference = {640, 960};
    auto widget = [&](std::string id, WidgetKind kind, glm::vec2 offset, glm::vec2 size, Vec3 color,
                      std::string text = {}) -> GameWidget & {
        auto &w = scene.canvas.widgets.emplace_back();
        w.id = std::move(id);
        w.kind = kind;
        w.group = "menu";
        w.offset = offset;
        w.size = size;
        w.color = color;
        w.text = std::move(text);
        return w;
    };
    widget("card", WidgetKind::Panel, {0, 0}, {480, 544}, {.10f, .14f, .22f}).opacity = .97f;
    widget("art", WidgetKind::Image, {0, -149}, {416, 180}, Vec3(1)).image = "UiBanner.ppm";
    widget("title", WidgetKind::Text, {0, -13}, {415, 44}, Vec3(0), "DOV UI LAB").textHeight = 34;
    widget("status", WidgetKind::Text, {0, 32}, {415, 33}, Vec3(0), "DEMO LOADING TEST").ink = {.68f, .78f,
                                                                                                .94f};
    widget("bar", WidgetKind::Progress, {0, 70}, {397, 14}, {.17f, .23f, .33f}).ink = {.38f, .76f, .99f};
    widget("start", WidgetKind::Button, {0, 132}, {397, 56}, {.14f, .38f, .64f}, "START").textHeight = 25;
    widget("help", WidgetKind::Button, {0, 197}, {397, 52}, {.20f, .25f, .36f}, "CONTROLS");
    auto &reopen = widget("reopen", WidgetKind::Button, {0, -24}, {240, 52}, {.12f, .25f, .42f}, "OPEN MENU");
    reopen.group = "game";
    reopen.anchor = {.5f, 1};
    return scene;
}

void writeUiLab(const fs::path &assets) {
    std::string image = "P6\n384 160\n255\n";
    for (int y = 0; y < 160; ++y)
        for (int x = 0; x < 384; ++x) {
            float a = float(x) / 383, b = float(y) / 159;
            int rx = x - 192, ry = y - 80;
            bool accent = std::abs(rx) + std::abs(ry) < 57;
            bool line = ((x + 2 * y) % 47 < 2);
            image.push_back(char(accent ? 128 : int(18 + 20 * a + line * 18)));
            image.push_back(char(accent ? 210 : int(44 + 35 * a + line * 20)));
            image.push_back(char(accent ? 252 : int(83 + 55 * a - 27 * b + line * 22)));
        }
    write(assets / "Textures/UiBanner.ppm", image);
    write(assets / "Scripts/UiLab.dovscript", R"(class UiLab extends Behaviour:
    private float progress = 0
    private bool loading = false

    override void start():
        UI.show("game", false)

    override void update(float dt):
        if UI.clicked("help") and not loading:
            UI.text("status", "TAB MOVE / ENTER SELECT")
        if UI.clicked("start") and not loading:
            progress = 0
            loading = true
        if loading:
            progress += dt * 0.65
            UI.progress("bar", progress)
            UI.text("status", "LOADING DEMO {}", progress * 100)
            if progress >= 1:
                UI.show("menu", false)
                UI.show("game", true)
                loading = false
        if UI.clicked("reopen"):
            UI.show("game", false)
            UI.show("menu", true)
            UI.progress("bar", 0)
            UI.text("status", "DEMO LOADING TEST")
)");
}
} // namespace Dov
