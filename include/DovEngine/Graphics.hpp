#pragma once
#include "Scene.hpp"
namespace Dov {
// When no file exists, authored scenes retain their output and sampler settings.
struct Graphics {
    int preset = 4, width = 1024, height = 640, fps = 60;
    bool vsync = true, overrideScene = false, post = true;
    float scale = 1;
    int aa = 0, shadowSize = 1024, textureSize = 8192, anisotropy = 1;
    float shadowDistance = 60, ao = 0, reflections = 0;
    bool hdr = false;
    float bloom = 0, exposure = 0;
    static Graphics quality(int index);
    static Graphics load(const fs::path &assets);
    void save(const fs::path &assets) const;
};
} // namespace Dov
