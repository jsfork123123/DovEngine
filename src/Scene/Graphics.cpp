#include <DovEngine/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
namespace Dov {
using J = nlohmann::json;
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Graphics, preset, width, height, fps, vsync, overrideScene,
                                                post, scale, aa, shadowSize, textureSize, anisotropy,
                                                shadowDistance, ao, reflections, hdr, bloom, exposure)
Graphics Graphics::quality(int i) {
    Graphics g;
    if (i < 0 || i > 3)
        return g;
    g.preset = i;
    g.overrideScene = true;
    g.width = i == 0 ? 1024 : i == 1 ? 1280 : 1920;
    g.height = i == 0 ? 576 : i == 1 ? 720 : 1080;
    g.scale = i == 0 ? .75f : 1.f;
    g.fps = i == 0 ? 30 : 60;
    g.aa = i == 0 ? 0 : i == 1 ? 1 : i == 2 ? 4 : 8;
    g.shadowSize = 512 << i;
    g.textureSize = 1024 << i;
    g.anisotropy = i == 0 ? 1 : 2 << i;
    g.shadowDistance = 20.f * (1 << i);
    g.post = g.hdr = i > 0;
    g.bloom = i * .1f;
    g.ao = i >= 2 ? 1.f : 0.f;
    g.reflections = i == 3 ? .3f : 0.f;
    return g;
}
Graphics Graphics::load(const fs::path &assets) {
    auto path = assets / "Graphics.json";
    if (!fs::exists(path))
        return {};
    try {
        auto g = J::parse(read(path)).get<Graphics>();
        auto power = [](int n, int lo, int hi) { return n >= lo && n <= hi && !(n & (n - 1)); };
        if (!power(g.shadowSize, 512, 4096) || !power(g.textureSize, 256, 8192) ||
            !power(g.anisotropy, 1, 16) || (g.aa && !power(g.aa, 1, 8)))
            throw std::runtime_error("Invalid quality setting");
        g.width = std::clamp(g.width, 320, 8192);
        g.height = std::clamp(g.height, 200, 8192);
        g.scale = std::clamp(g.scale, .25f, 2.f);
        g.preset = std::clamp(g.preset, 0, 4);
        g.fps = std::clamp(g.fps, 0, 360);
        g.shadowDistance = std::clamp(g.shadowDistance, 1.f, 100000.f);
        g.ao = std::clamp(g.ao, 0.f, 3.f);
        g.reflections = std::clamp(g.reflections, 0.f, 1.f);
        g.bloom = std::clamp(g.bloom, 0.f, 5.f);
        g.exposure = std::clamp(g.exposure, -16.f, 16.f);
        return g;
    } catch (const std::exception &e) {
        log(std::string("Graphics.json ignored: ") + e.what());
        return {};
    }
}
void Graphics::save(const fs::path &assets) const {
    write(assets / "Graphics.json", J(*this).dump(2));
}
} // namespace Dov
