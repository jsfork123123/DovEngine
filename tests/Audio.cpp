#include <DovEngine/Audio.hpp>
#include <DovEngine/Project.hpp>
#include <DovEngine/Script.hpp>
#include <SDL3/SDL.h>
#include <array>
#include <cmath>
#include <iostream>

using namespace Dov;
static void check(bool passed, const char *why) {
    if (!passed)
        throw std::runtime_error(why);
}
static float energy(std::span<const float> samples, unsigned channel) {
    float power = 0;
    for (size_t i = channel; i < samples.size(); i += 2)
        power += samples[i] * samples[i];
    return power;
}
int main() try {
    auto root = fs::temp_directory_path() / uuid();
    auto project = Project::create(root, "AudioLab", "Audio Lab");
    auto scene = project.load();
    auto directory = project.root() / "Assets/Audio";
    auto serialized = scene.serialize();
    check(Scene::parse(serialized).serialize() == serialized, "audio serialization");
    const auto listener = scene.audioListeners.begin()->first;
    const auto emitter = scene.audioSources.begin()->first;
    scene.at(listener).transform = {};
    auto &source = scene.audioSources.at(emitter);
    source.nearDistance = 2;
    source.farDistance = 8;
    source.loop = false;
    source.playOnStart = false;
    scene.at(emitter).parent.clear();
    scene.at(emitter).transform.position = {1, 0, 0};

    Script::World world;
    scene.scripts[emitter] = {{"Sound.dovscript"}};
    world.start(scene, project.root() / "Assets/Scripts",
                {{"Sound.dovscript", R"(class Sound extends Behaviour:
    override void start():
        audio.volume = 0.75
        Audio.play()

    override void update(float dt):
        if Input.getKeyDown("Space"):
            Audio.stop()
)"}});
    check(!world.errors() && source.volume == .75f, "audio script start");
    Audio::Mixer mixer(directory);
    std::array<float, 4096> samples;
    mixer.sync(scene);
    mixer.render(samples);
    check(energy(samples, 1) > .01f && energy(samples, 0) < .00001f, "spatial right channel");
    auto near = energy(samples, 1);
    scene.at(emitter).transform.position = {-1, 0, 0};
    scene.audioCommands[emitter].sequence++;
    mixer.sync(scene);
    mixer.render(samples);
    check(energy(samples, 0) > .01f && energy(samples, 1) < .00001f, "spatial left channel");
    scene.at(emitter).transform.position = {-6, 0, 0};
    scene.audioCommands[emitter].sequence++;
    mixer.sync(scene);
    mixer.render(samples);
    check(energy(samples, 0) > 0 && energy(samples, 0) < near * .2f, "distance attenuation");
    world.advance(scene, 1.f / 60, {"SPACE"});
    mixer.sync(scene);
    mixer.render(samples);
    check(!world.errors() && !mixer.active() && energy(samples, 0) == 0, "script stops playback");

    source.spatial = false;
    scene.audioCommands[emitter] = {scene.audioCommands.at(emitter).sequence + 1, true};
    mixer.sync(scene);
    mixer.render(samples);
    check(std::abs(energy(samples, 0) - energy(samples, 1)) < .00001f && energy(samples, 0) > .01f,
          "non-spatial plays both channels");
    for (int i = 0; i < 30; ++i)
        mixer.render(samples);
    check(!mixer.active(), "one shot ends");
    source.loop = true;
    scene.audioCommands[emitter].sequence++;
    mixer.sync(scene);
    for (int i = 0; i < 30; ++i)
        mixer.render(samples);
    check(mixer.active(), "loop continues");

    // Exercise the real SDL device stream through the dummy driver.
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    bool deviceError = false;
    setLogSink([&](std::string message) {
        if (message.starts_with("Audio device"))
            deviceError = true;
    });
    Audio::Playback playback;
    playback.start(directory);
    playback.update(scene);
    check((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) && !deviceError, "SDL audio device and queue");
    playback.pause(true);
    playback.update(scene);
    playback.pause(false);
    playback.update(scene);
    playback.stop();
    setLogSink({});
    check(!deviceError, "playback pause and stop");
    fs::remove_all(root);
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
