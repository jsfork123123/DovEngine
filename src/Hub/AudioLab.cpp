#include <DovEngine/Scene.hpp>
#include <cmath>

namespace Dov {
Scene audioLab() {
    Scene scene;
    auto camera = scene.create("Camera and Audio Listener", "Camera");
    scene.at(camera).transform = {{0, 3, 7}, {-18, 0, 0}};
    scene.audioListeners[camera] = {};
    auto light = scene.create("Sun", "Light");
    scene.at(light).transform.rotation = {-55, -27, 0};
    auto floor = scene.create("Floor", "Cube");
    scene.at(floor).transform = {{0, -.1f, 0}, {}, {12, .2f, 10}};
    scene.meshes[floor].albedo = {.22f, .30f, .39f};
    auto pivot = scene.create("Orbit");
    scene.spins[pivot].degrees = {0, 65, 0};
    auto emitter = scene.create("Moving Audio Source", "Sphere");
    scene.at(emitter).parent = pivot;
    scene.at(emitter).transform.position = {3, .75f, 0};
    scene.meshes[emitter].albedo = {.96f, .53f, .17f};
    scene.audioSources[emitter] = {"Beacon.wav", .55f, 2, 14, true, true, true, true};
    return scene;
}

void generateAudioLabClip(const fs::path &directory) {
    constexpr unsigned rate = 48000, frames = rate / 2;
    std::string wav;
    auto bytes = [&](unsigned value, int count) {
        for (int i = 0; i < count; ++i)
            wav.push_back(char((value >> (8 * i)) & 255));
    };
    wav += "RIFF";
    bytes(36 + frames * 2, 4);
    wav += "WAVEfmt ";
    bytes(16, 4);
    bytes(1, 2);
    bytes(1, 2);
    bytes(rate, 4);
    bytes(rate * 2, 4);
    bytes(2, 2);
    bytes(16, 2);
    wav += "data";
    bytes(frames * 2, 4);
    for (unsigned i = 0; i < frames; ++i) {
        float t = float(i) / rate;
        float envelope = std::min(t * 100.f, 1.f) * std::exp(-t * 14.f);
        float pi2 = glm::two_pi<float>();
        float sample = std::sin(pi2 * 440 * t) * .7f + std::sin(pi2 * 660 * t) * .3f;
        bytes(unsigned(int(13000 * sample * envelope)), 2);
    }
    write(directory / "Beacon.wav", wav);
}
} // namespace Dov
