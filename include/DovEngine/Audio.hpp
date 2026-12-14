#pragma once
#include "Scene.hpp"
#include <memory>
#include <span>

namespace Dov::Audio {
inline constexpr int sampleRate = 48000;
fs::path location(const fs::path &directory, const std::string &clip);
void validateWav(const fs::path &file);

class Mixer {
    struct State;
    std::unique_ptr<State> state;

  public:
    explicit Mixer(fs::path directory);
    ~Mixer();
    void sync(const Scene &scene);
    void render(std::span<float> stereo);
    bool active() const;
};

class Playback {
    struct State;
    std::unique_ptr<State> state;

  public:
    Playback();
    ~Playback();
    void start(const fs::path &directory);
    void update(const Scene &scene);
    void pause(bool paused);
    void stop();
};
} // namespace Dov::Audio
