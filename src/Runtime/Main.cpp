#include <DovEngine/Script.hpp>
#include <DovEngine/Physics.hpp>
#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <chrono>
#include <iostream>
using namespace Dov;
static int run(int argc, char **argv) {
    Scene scene = Scene::demo();
    fs::path scripts;
    std::string api = "Vulkan";
    int limit = 0;
    for (int i = 1; i < argc; i++) {
        std::string option = argv[i];
        if (option == "--gl")
            api = "OpenGL";
        else if (option == "--vk")
            api = "Vulkan";
        else if (option == "--frames" && i + 1 < argc)
            limit = std::stoi(argv[++i]);
        else if (option == "--save-demo" && i + 1 < argc) {
            write(utf8Path(argv[++i]), scene.serialize());
            return 0;
        } else if (option == "--help") {
            std::cout << "DovRuntime [file.dovscene] [--vk|--gl (deprecated)] [--frames N]\nWASD, Q/E, right mouse, "
                         "Space, R, Esc\n";
            return 0;
        } else {
            auto file = fs::absolute(utf8Path(argv[i]));
            auto dir = file.parent_path();
            while (dir.has_parent_path() && dir != dir.parent_path() && dir.filename() != "Assets")
                dir = dir.parent_path();
            Assets::use(dir);
            scripts = dir / "Scripts";
            scene = Scene::parse(read(file));
        }
    }
    auto cam = scene.camera();
    if (!cam)
        throw std::runtime_error("Scene needs an active Camera");
    Script::World world;
    world.start(scene, scripts);
    auto finish = [&] {
        world.stop(scene);
        return world.errors() ? 2 : 0;
    };
    bool scripted = std::any_of(scene.scripts.begin(), scene.scripts.end(), [&](const auto &pair) {
        return scene.enabled(pair.first) && std::any_of(pair.second.begin(), pair.second.end(),
            [](const ScriptComponent &sc) { return sc.enabled; });
    });
    auto r = renderer(api);
    auto title = "DovEngine   /   " + r->device();
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(title.c_str(), 1024, 640, SDL_WINDOW_RESIZABLE), SDL_DestroyWindow);
    if (!window)
        throw std::runtime_error(SDL_GetError());
    SDL_SetWindowMinimumSize(window.get(), 320, 200);
    auto &t = scene.at(*cam).transform;
    auto initial = t;
    using clock = std::chrono::steady_clock;
    auto last = clock::now();
    bool paused = false;
    int count = 0;
    while (true) {
        auto now = clock::now();
        float dt = std::min(.1f, std::chrono::duration<float>(now - last).count());
        last = now;
        glm::vec2 mouseDelta{0};
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                return finish();
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                if (e.key.key == SDLK_ESCAPE)
                    return finish();
                if (!scripted && e.key.key == SDLK_SPACE)
                    paused = !paused;
                if (!scripted && e.key.key == SDLK_R)
                    t = initial;
            }
            if (e.type == SDL_EVENT_MOUSE_MOTION)
                mouseDelta += glm::vec2(e.motion.xrel, e.motion.yrel);
            if (!scripted && e.type == SDL_EVENT_MOUSE_MOTION && (e.motion.state & SDL_BUTTON_RMASK)) {
                t.rotation.x = glm::clamp(t.rotation.x - e.motion.yrel * .2f, -89.f, 89.f);
                t.rotation.y -= e.motion.xrel * .2f;
            }
        }
        auto k = SDL_GetKeyboardState(nullptr);
        auto local = Vec3(k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A], k[SDL_SCANCODE_E] - k[SDL_SCANCODE_Q],
                          k[SDL_SCANCODE_S] - k[SDL_SCANCODE_W]);
        Script::Keys keys;
        for (int i = 0; i < 26; ++i)
            if (k[SDL_SCANCODE_A + i])
                keys.insert(std::string(1, char('A' + i)));
        for (int i = 0; i < 9; ++i)
            if (k[SDL_SCANCODE_1 + i]) keys.insert(std::string(1, char('1' + i)));
        if (k[SDL_SCANCODE_0]) keys.insert("0");
        if (k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL]) keys.insert("CTRL");
        if (k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_RALT]) keys.insert("ALT");
        if (k[SDL_SCANCODE_TAB]) keys.insert("TAB");
        if (k[SDL_SCANCODE_BACKSPACE]) keys.insert("BACKSPACE");
        auto buttons = SDL_GetMouseState(nullptr, nullptr);
        if (buttons & SDL_BUTTON_LMASK) keys.insert("MOUSELEFT");
        if (buttons & SDL_BUTTON_RMASK) keys.insert("MOUSERIGHT");
        if (buttons & SDL_BUTTON_MMASK) keys.insert("MOUSEMIDDLE");
        if (k[SDL_SCANCODE_SPACE])
            keys.insert("SPACE");
        if (k[SDL_SCANCODE_RETURN])
            keys.insert("ENTER");
        if (k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT])
            keys.insert("SHIFT");
        if (k[SDL_SCANCODE_LEFT])
            keys.insert("LEFT");
        if (k[SDL_SCANCODE_RIGHT])
            keys.insert("RIGHT");
        if (k[SDL_SCANCODE_UP])
            keys.insert("UP");
        if (k[SDL_SCANCODE_DOWN])
            keys.insert("DOWN");
        if (!scripted)
            Physics::setPosition(scene, *cam, t.position + glm::mat3(t.orientation()) * local * (dt * 4.f));
        if (!paused)
            world.advance(scene, dt, keys, mouseDelta);
        auto surf = SDL_GetWindowSurface(window.get());
        if (!surf)
            throw std::runtime_error(SDL_GetError());
        if (surf->w < 1 || surf->h < 1) {
            SDL_Delay(50);
            continue;
        }
        auto frame = compose(scene, scene.cameras.at(*cam), scene.world(*cam), float(surf->w) / surf->h);
        auto &im = r->render(frame, surf->w, surf->h);
        if (!SDL_ConvertPixels(im.width, im.height, SDL_PIXELFORMAT_RGBA32, im.pixels.data(), 4 * im.width,
                               surf->format, surf->pixels, surf->pitch) ||
            !SDL_UpdateWindowSurface(window.get()))
            throw std::runtime_error(SDL_GetError());
        if (limit > 0 && ++count >= limit)
            return finish();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - now).count();
        if (ms < 16)
            SDL_Delay(Uint32(16 - ms));
    }
}
int main(int argc, char **argv) {
    int status = 1;
    try {
        if (!SDL_Init(SDL_INIT_VIDEO))
            throw std::runtime_error(SDL_GetError());
        status = run(argc, argv);
    } catch (std::exception &e) {
        log(e.what());
        if (argc == 1)
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DovRuntime", e.what(), nullptr);
    }
    SDL_Quit();
    return status;
}
