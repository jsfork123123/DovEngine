#include <DovEngine/Audio.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <set>

namespace Dov::Audio {
namespace {
constexpr SDL_AudioSpec format{SDL_AUDIO_F32, 2, sampleRate};
constexpr size_t maxBytes = 32 * 1024 * 1024, cacheBytes = 128 * 1024 * 1024;
void check(bool success) {
    if (!success)
        throw std::runtime_error(SDL_GetError());
}
std::vector<float> decode(const fs::path &file) {
    if (fs::file_size(file) > maxBytes)
        throw std::runtime_error("WAV exceeds 32 MiB");
    auto data = read(file);
    SDL_AudioSpec source{};
    Uint8 *samples = nullptr;
    Uint32 length = 0;
    auto input = SDL_IOFromConstMem(data.data(), data.size());
    check(input != nullptr);
    check(SDL_LoadWAV_IO(input, true, &source, &samples, &length));
    std::unique_ptr<Uint8, decltype(&SDL_free)> inputSamples(samples, SDL_free);
    int frame = SDL_AUDIO_FRAMESIZE(source);
    if (!length || frame <= 0 || source.freq <= 0 || source.channels > 8 ||
        double(length) / frame * sampleRate / source.freq * 2 * sizeof(float) > maxBytes)
        throw std::runtime_error("WAV is empty or exceeds the decoded clip limit");
    int outputBytes = 0;
    Uint8 *output = nullptr;
    check(SDL_ConvertAudioSamples(&source, samples, int(length), &format, &output, &outputBytes));
    std::unique_ptr<Uint8, decltype(&SDL_free)> converted(output, SDL_free);
    if (outputBytes <= 0 || outputBytes % (2 * sizeof(float)) || size_t(outputBytes) > maxBytes)
        throw std::runtime_error("Invalid converted WAV length");
    std::vector<float> clip(outputBytes / sizeof(float));
    std::memcpy(clip.data(), output, outputBytes);
    for (auto &value : clip)
        if (!std::isfinite(value))
            value = 0;
    return clip;
}
} // namespace

fs::path location(const fs::path &directory, const std::string &clip) {
    auto part = utf8Path(clip);
    auto ext = part.extension().string();
    for (char &ch : ext)
        ch = char(std::tolower(static_cast<unsigned char>(ch)));
    if (clip.size() > 200 || clip.find_first_of("/\\:") != clip.npos || clip.find('\0') != clip.npos ||
        part.has_root_path() || part.has_parent_path() || ext != ".wav" || fs::is_symlink(directory))
        throw std::runtime_error("Expected a WAV file in Assets/Audio");
    auto path = directory / part;
    if (fs::is_symlink(path) || !fs::is_regular_file(path))
        throw std::runtime_error("Missing or linked WAV file " + clip);
    return path;
}
void validateWav(const fs::path &file) {
    decode(file);
}

struct Mixer::State {
    struct Voice {
        std::string clip;
        size_t cursor = 0;
        unsigned sequence = 0;
        float left = 0, right = 0;
        bool playing = false, spatial = false, loop = false;
    };
    fs::path directory;
    std::map<std::string, std::vector<float>> clips;
    std::set<std::string> failures;
    std::map<Id, Voice> voices;
    size_t cached = 0;
};
Mixer::Mixer(fs::path directory) : state(std::make_unique<State>()) {
    state->directory = std::move(directory);
}
Mixer::~Mixer() = default;
void Mixer::sync(const Scene &scene) {
    std::optional<Id> listener;
    float master = 1;
    for (const auto &object : scene.objects) {
        auto it = scene.audioListeners.find(object.id);
        if (it != scene.audioListeners.end() && it->second.enabled && scene.enabled(object.id)) {
            listener = object.id;
            master = it->second.volume;
            break;
        }
    }
    if (!listener)
        listener = scene.camera();
    Vec3 position(0), right(1, 0, 0);
    if (listener) {
        const auto matrix = scene.world(*listener);
        position = Vec3(matrix[3]);
        auto axis = Vec3(matrix[0]);
        if (glm::length(axis) > 1e-6f)
            right = glm::normalize(axis);
    }
    std::erase_if(state->voices, [&](const auto &entry) {
        auto source = scene.audioSources.find(entry.first);
        return source == scene.audioSources.end() || !source->second.enabled || source->second.clip.empty() ||
               !scene.contains(entry.first) || !scene.enabled(entry.first);
    });
    for (const auto &[id, source] : scene.audioSources) {
        if (!source.enabled || source.clip.empty() || !scene.contains(id) || !scene.enabled(id))
            continue;
        auto [it, fresh] = state->voices.try_emplace(id);
        auto &voice = it->second;
        if (fresh || voice.clip != source.clip) {
            voice = {};
            voice.clip = source.clip;
            voice.playing = source.playOnStart;
        }
        if (auto cmd = scene.audioCommands.find(id);
            cmd != scene.audioCommands.end() && cmd->second.sequence != voice.sequence) {
            voice.sequence = cmd->second.sequence;
            voice.playing = cmd->second.play;
            voice.cursor = 0;
        }
        voice.spatial = source.spatial;
        voice.loop = source.loop;
        voice.left = voice.right = master * source.volume;
        if (source.spatial && listener) {
            Vec3 delta = Vec3(scene.world(id)[3]) - position;
            auto distance = glm::length(delta);
            float pan = distance > 1e-6f ? std::clamp(glm::dot(delta / distance, right), -1.f, 1.f) : 0;
            float width = std::max(.0001f, source.farDistance - source.nearDistance);
            float gain = std::clamp(1 - (distance - source.nearDistance) / width, 0.f, 1.f);
            voice.left *= gain * std::sqrt((1 - pan) * .5f);
            voice.right *= gain * std::sqrt((1 + pan) * .5f);
        }
        if (voice.playing && !state->clips.contains(voice.clip)) {
            if (state->failures.contains(voice.clip)) {
                voice.playing = false;
                continue;
            }
            try {
                auto samples = decode(location(state->directory, voice.clip));
                auto bytes = samples.size() * sizeof(float);
                if (state->cached + bytes > cacheBytes)
                    throw std::runtime_error("Audio cache limit reached");
                state->clips.emplace(voice.clip, std::move(samples));
                state->cached += bytes;
            } catch (const std::exception &error) {
                state->failures.insert(voice.clip);
                voice.playing = false;
                log("Audio / " + voice.clip + " / " + error.what());
            }
        }
    }
}
bool Mixer::active() const {
    return std::ranges::any_of(state->voices, [](const auto &entry) { return entry.second.playing; });
}
void Mixer::render(std::span<float> stereo) {
    std::fill(stereo.begin(), stereo.end(), 0);
    for (auto &[id, voice] : state->voices) {
        if (!voice.playing)
            continue;
        const auto &clip = state->clips.at(voice.clip);
        for (size_t sample = 0; sample + 1 < stereo.size(); sample += 2) {
            auto a = clip[voice.cursor], b = clip[voice.cursor + 1];
            if (voice.spatial)
                a = b = (a + b) * .5f;
            stereo[sample] += a * voice.left;
            stereo[sample + 1] += b * voice.right;
            voice.cursor += 2;
            if (voice.cursor == clip.size()) {
                voice.cursor = 0;
                if (!voice.loop) {
                    voice.playing = false;
                    break;
                }
            }
        }
    }
    for (auto &sample : stereo)
        sample = std::clamp(sample, -1.f, 1.f);
}

struct Playback::State {
    Mixer mixer;
    SDL_AudioStream *stream = nullptr;
    bool initialized = false, failed = false, paused = false;
    explicit State(const fs::path &directory) : mixer(directory) {}
    ~State() {
        if (stream)
            SDL_DestroyAudioStream(stream);
        if (initialized)
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
};
Playback::Playback() = default;
Playback::~Playback() = default;
void Playback::start(const fs::path &directory) {
    state = std::make_unique<State>(directory);
}
void Playback::stop() {
    state.reset();
}
void Playback::pause(bool paused) {
    if (!state || state->paused == paused)
        return;
    state->paused = paused;
    if (state->stream) {
        if (paused)
            SDL_PauseAudioStreamDevice(state->stream);
        else
            SDL_ResumeAudioStreamDevice(state->stream);
    }
}
void Playback::update(const Scene &scene) {
    if (!state || state->paused || state->failed || (scene.audioSources.empty() && !state->stream))
        return;
    state->mixer.sync(scene);
    if (!state->mixer.active())
        return;
    try {
        if (!state->stream) {
            check(SDL_InitSubSystem(SDL_INIT_AUDIO));
            state->initialized = true;
            state->stream =
                SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, nullptr, nullptr);
            check(state->stream != nullptr);
            check(SDL_ResumeAudioStreamDevice(state->stream));
        }
        int queued = SDL_GetAudioStreamQueued(state->stream);
        check(queued >= 0);
        constexpr int target = sampleRate / 20 * 2;
        int missing = target - queued / int(sizeof(float));
        if (missing < 2)
            return;
        std::array<float, target> buffer{};
        auto count = size_t(missing / 2 * 2);
        state->mixer.render(std::span(buffer.data(), count));
        check(SDL_PutAudioStreamData(state->stream, buffer.data(), int(count * sizeof(float))));
    } catch (const std::exception &error) {
        state->failed = true;
        log("Audio device / " + std::string(error.what()));
    }
}
} // namespace Dov::Audio
