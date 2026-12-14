#include <DovEngine/DriverProbe.hpp>
#include <DovEngine/Script.hpp>
#include <DovEngine/Physics.hpp>
#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <DovEngine/Audio.hpp>
#include <DovEngine/GameUI.hpp>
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
    Graphics graphics;
    std::string title = "DovEngine";
    const auto base = SDL_GetBasePath();
    if (!base) throw std::runtime_error(SDL_GetError());
    const auto data = utf8Path(base) / "GameData";
    bool standalone = fs::is_directory(data);
    if (standalone) {
        title = read(data / "title.txt");
        Assets::use(data / "Assets");
        graphics = Graphics::load(data / "Assets");
        scripts = data / "Assets/Scripts";
        scene = Scene::parse(read(data / "Main.dovscene"));
    }
    bool forceReadback = false, requirePresent = false;
    for (int i = 1; i < argc; i++) {
        std::string option = argv[i];
        if (option == "--offscreen")
            forceReadback = true;
        else if (option == "--check-swapchain")
            requirePresent = true;
        else if (option == "--gl")
            api = "OpenGL";
        else if (option == "--vk")
            api = "Vulkan";
        else if (option == "--frames" && i + 1 < argc)
            limit = std::stoi(argv[++i]);
        else if (option == "--save-demo" && i + 1 < argc) {
            write(utf8Path(argv[++i]), scene.serialize());
            return 0;
        } else if (option == "--help") {
            std::cout << "DovRuntime [file.dovscene] [--vk|--gl (deprecated)] [--frames N] "
                         "[--offscreen]\nWASD, Q/E, right mouse, "
                         "Space, R, Esc\n";
            return 0;
        } else {
            auto file = fs::absolute(utf8Path(argv[i]));
            auto dir = file.parent_path();
            while (dir.has_parent_path() && dir != dir.parent_path() && dir.filename() != "Assets")
                dir = dir.parent_path();
            Assets::use(dir);
            graphics = Graphics::load(dir);
            scripts = dir / "Scripts";
            scene = Scene::parse(read(file));
        }
    }
#ifdef _WIN32
    if (api != "OpenGL" && !forceReadback)
        prepareVulkanDriver();
#endif
    auto cam = scene.camera();
    if (!cam)
        throw std::runtime_error("Scene needs an active Camera");
    Script::World world;
    world.start(scene, scripts);
    Audio::Playback audio;
    audio.start(scripts.parent_path() / "Audio");
    auto finish = [&] {
        world.stop(scene);
        return world.errors() ? 2 : 0;
    };
    bool scripted = std::any_of(scene.scripts.begin(), scene.scripts.end(), [&](const auto &pair) {
        return scene.enabled(pair.first) && std::any_of(pair.second.begin(), pair.second.end(),
                                                        [](const ScriptComponent &sc) { return sc.enabled; });
    });
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(nullptr, SDL_DestroyWindow);
    std::unique_ptr<DovRHI> r;
    if (api != "OpenGL" && !forceReadback) {
        window.reset(SDL_CreateWindow("DovEngine", graphics.width, graphics.height,
                                      SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN));
        try {
            if (!window)
                throw std::runtime_error(SDL_GetError());
            r = renderer(api, {window.get()});
        } catch (const std::exception &e) {
            if (requirePresent)
                throw;
            log(std::string("Swapchain unavailable, using CPU presentation: ") + e.what());
            window.reset();
        }
    }
    if (!r) {
        r = renderer(api);
        window.reset(SDL_CreateWindow("DovEngine", graphics.width, graphics.height, SDL_WINDOW_RESIZABLE));
        if (!window)
            throw std::runtime_error(SDL_GetError());
    }
    SDL_SetWindowTitle(window.get(), (standalone ? title : title + "   /   " + r->device()).c_str());
    SDL_SetWindowMinimumSize(window.get(), 320, 200);
    auto &t = scene.at(*cam).transform;
    auto initial = t;
    using clock = std::chrono::steady_clock;
    auto last = clock::now();
    auto started = last;
    double gpuSum = 0, cpuSum = 0;
    int measured = 0;
    bool paused = false;
    int count = 0;
    bool uiMouseHeld = false;
    while (true) {
        bool relative = scene.captureMouse && !GameUI::modal(scene);
        if (relative != SDL_GetWindowRelativeMouseMode(window.get()))
            SDL_SetWindowRelativeMouseMode(window.get(), relative);
        auto now = clock::now();
        float dt = std::min(.1f, std::chrono::duration<float>(now - last).count());
        last = now;
        glm::vec2 mouseDelta{0};
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                return finish();
            if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                GameUI::pointer(scene,GameUI::Pointer::Cancel,{},1);
                uiMouseHeld=false;
            }
            if (!relative && (e.type==SDL_EVENT_MOUSE_MOTION ||
                ((e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP) &&
                 e.button.button==SDL_BUTTON_LEFT))) {
                int width=0,height=0;
                if (SDL_GetWindowSize(window.get(),&width,&height) && width>0 && height>0) {
                    bool motion=e.type==SDL_EVENT_MOUSE_MOTION;
                    auto event=motion ? GameUI::Pointer::Move : e.type==SDL_EVENT_MOUSE_BUTTON_DOWN
                        ? GameUI::Pointer::Press : GameUI::Pointer::Release;
                    auto point=motion ? glm::vec2(e.motion.x,e.motion.y) : glm::vec2(e.button.x,e.button.y);
                    bool consumed=GameUI::pointer(scene,event,point/glm::vec2(width,height),float(width)/height);
                    if (event==GameUI::Pointer::Press) uiMouseHeld=consumed;
                    if (event==GameUI::Pointer::Release) uiMouseHeld=false;
                    if (consumed) continue;
                }
            }
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                if (e.key.key == SDLK_TAB || e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER)
                    if (GameUI::keyboard(scene,e.key.key!=SDLK_TAB,(e.key.mod&SDL_KMOD_SHIFT)!=0)) continue;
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
            if (k[SDL_SCANCODE_1 + i])
                keys.insert(std::string(1, char('1' + i)));
        if (k[SDL_SCANCODE_0])
            keys.insert("0");
        if (k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL])
            keys.insert("CTRL");
        if (k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_RALT])
            keys.insert("ALT");
        if (k[SDL_SCANCODE_TAB] && !GameUI::modal(scene))
            keys.insert("TAB");
        if (k[SDL_SCANCODE_BACKSPACE])
            keys.insert("BACKSPACE");
        auto buttons = SDL_GetMouseState(nullptr, nullptr);
        if ((buttons & SDL_BUTTON_LMASK) && !uiMouseHeld && !GameUI::modal(scene))
            keys.insert("MOUSELEFT");
        if (buttons & SDL_BUTTON_RMASK)
            keys.insert("MOUSERIGHT");
        if (buttons & SDL_BUTTON_MMASK)
            keys.insert("MOUSEMIDDLE");
        if (k[SDL_SCANCODE_SPACE])
            keys.insert("SPACE");
        if (k[SDL_SCANCODE_RETURN] && !GameUI::modal(scene))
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
        audio.pause(paused);
        if (!paused) {
            world.advance(scene, dt, keys, mouseDelta);
            audio.update(scene);
        }
        int w = 0, h = 0;
        if (!SDL_GetWindowSizeInPixels(window.get(), &w, &h))
            throw std::runtime_error(SDL_GetError());
        if (w <= 0 || h <= 0 || (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED)) {
            SDL_Delay(50);
            continue;
        }
        auto frame = compose(scene, scene.cameras.at(*cam), scene.world(*cam), float(w) / h, false,
                             r->indexed(), graphics);
        if (r->presenting())
            r->present(frame, w, h);
        else {
            auto surf = SDL_GetWindowSurface(window.get());
            if (!surf)
                throw std::runtime_error(SDL_GetError());
            auto &im = r->render(frame, surf->w, surf->h);
            if (!SDL_ConvertPixels(im.width, im.height, SDL_PIXELFORMAT_RGBA32, im.pixels.data(),
                                   4 * im.width, surf->format, surf->pixels, surf->pitch) ||
                !SDL_UpdateWindowSurface(window.get()))
                throw std::runtime_error(SDL_GetError());
        }
        auto telemetry = r->counters();
        cpuSum += std::chrono::duration<double, std::milli>(clock::now() - now).count();
        if (telemetry.gpuMs >= 0) {
            gpuSum += telemetry.gpuMs;
            ++measured;
        }
        ++count;
        if (requirePresent && count == 3)
            SDL_SetWindowSize(window.get(), 640, 400);
        if (limit > 0 && count >= limit) {
            auto stats = r->counters();
            std::cout << "frames=" << stats.frames << " mesh uploads=" << stats.uploads
                      << " draw calls=" << stats.drawCalls << " bytes uploaded=" << stats.uploadedBytes
                      << " internal=" << stats.renderWidth << "x" << stats.renderHeight << " aa=" << stats.aa
                      << " triangles=" << frame.triangles() << " gpu_allocated_bytes=" << stats.localBytes
                      << " cpu_frame_ms=" << cpuSum / count
                      << " gpu_ms=" << (measured ? gpuSum / measured : -1) << " wall_frame_ms="
                      << std::chrono::duration<double, std::milli>(clock::now() - started).count() / count
                      << " readbacks=" << stats.readbacks << " swapchains=" << stats.rebuilds << std::endl;
            if (requirePresent && (!r->presenting() || stats.readbacks || stats.rebuilds < 2 ||
                                   stats.frames < 4 || !stats.uploads))
                throw std::runtime_error("Swapchain resize or presentation failed");
            return finish();
        }
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - now).count();
        if (graphics.fps > 0) {
            auto budget = 1000. / graphics.fps;
            if (ms < budget)
                SDL_Delay(Uint32(budget - ms));
        }
    }
}
int main(int argc, char **argv) {
#ifdef _WIN32
    if (argc == 3 && std::string_view(argv[1]) == "--dov-vk-probe")
        return Dov::driverProbeMain(argv[2]);
#endif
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
