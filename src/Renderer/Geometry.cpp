#include <DovEngine/GameUI.hpp>
#include "Hud.hpp"
#include <DovEngine/RHI.hpp>
#include <DovEngine/Assets.hpp>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <bit>
#include "Shadows.hpp"
namespace Dov {
using Tri = std::array<Vec3, 3>;
static std::vector<Tri> geometry(const std::string &kind) {
    std::vector<Tri> out;
    auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        out.push_back({a, b, c});
        out.push_back({a, c, d});
    };
    if (kind == "Triangle")
        out.push_back({Vec3(-.5, -.5, 0), Vec3(.5, -.5, 0), Vec3(0, .5, 0)});
    else if (kind == "Quad" || kind == "Sprite")
        quad({-.5, -.5, 0}, {.5, -.5, 0}, {.5, .5, 0}, {-.5, .5, 0});
    else if (kind == "Plane")
        quad({-.5, 0, .5}, {.5, 0, .5}, {.5, 0, -.5}, {-.5, 0, -.5});
    else if (kind == "Cube") {
        for (int k = 0; k < 3; k++)
            for (int s : {-1, 1}) {
                Vec3 n{}, u{}, v{};
                n[k] = s * .5f;
                u[(k + 1) % 3] = .5f;
                v[(k + 2) % 3] = s * .5f;
                quad(n - u - v, n + u - v, n + u + v, n - u + v);
            }
    } else if (kind == "Sphere" || kind == "Cylinder" || kind == "Capsule") {
        auto pt = [&](int i, int j) {
            float a = glm::two_pi<float>() * i / 24, b = glm::pi<float>() * (j / 16.f - .5f);
            float r = .5f * std::cos(b), y = .5f * std::sin(b);
            if (kind == "Cylinder") {
                r = .5f;
                y = j ? .5f : -.5f;
            }
            if (kind == "Capsule") {
                r *= .6f;
                y = .6f * y + (j < 8 ? -.2f : .2f);
            }
            return Vec3(r * std::cos(a), y, r * std::sin(a));
        };
        for (int i = 0; i < 24; i++) {
            int rings = kind == "Cylinder" ? 1 : 16;
            for (int j = 0; j < rings; j++)
                quad(pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j));
            if (rings == 1) {
                out.push_back({Vec3(0, .5, 0), pt(i + 1, 1), pt(i, 1)});
                out.push_back({Vec3(0, -.5, 0), pt(i, 0), pt(i + 1, 0)});
            }
        }
    } else
        throw std::runtime_error("Unknown primitive " + kind);
    return out;
}
static const std::vector<Tri> &primitive(const std::string &kind) {
    if (kind.starts_with("model:"))
        return Assets::model(kind.substr(6)).triangles;
    thread_local std::map<std::string, std::vector<Tri>> cache;
    if (!cache.contains(kind))
        cache.emplace(kind, geometry(kind));
    return cache.at(kind);
}
// Clip the entire local bounding box against each homogeneous frustum plane.
static bool outside(const Mat4 &m) {
    unsigned mask = 63;
    for (int k = 0; k < 8; ++k) {
        auto p = m * glm::vec4((k & 1) ? .5f : -.5f, (k & 2) ? .5f : -.5f, (k & 4) ? .5f : -.5f, 1);
        unsigned side = 0;
        for (int j = 0; j < 3; j++) {
            if (p[j] < -p.w)
                side |= 1u << (2 * j);
            if (p[j] > p.w)
                side |= 2u << (2 * j);
        }
        mask &= side;
    }
    return mask != 0;
}
// Cache in local space. UV seams and discontinuous normals have distinct keys.
static std::shared_ptr<const IndexedMesh> indexedMesh(const Mesh &mesh) {
    thread_local uint64_t epoch{};
    thread_local std::map<std::string, std::shared_ptr<const IndexedMesh>> meshes;
    if (epoch != Assets::revision()) {
        meshes.clear();
        epoch = Assets::revision();
    }
    if (auto it = meshes.find(mesh.shape); it != meshes.end())
        return it->second;
    auto data = std::make_shared<IndexedMesh>();
    struct Hash {
        size_t operator()(const std::array<float, 8> &key) const {
            size_t h = 0;
            for (float f : key)
                h = h * 16777619u ^ std::hash<float>{}(f);
            return h;
        }
    };
    std::unordered_map<std::array<float, 8>, uint32_t, Hash> lookup;
    auto &tris = primitive(mesh.shape);
    auto modelData = mesh.shape.starts_with("model:") ? &Assets::model(mesh.shape.substr(6)) : nullptr;
    for (size_t index = 0; index < tris.size(); ++index) {
        auto &t = tris[index];
        Vec3 n = glm::cross(t[1] - t[0], t[2] - t[0]);
        if (glm::dot(n, n) < 1.e-20f)
            continue;
        auto normal = glm::abs(glm::cross(t[1] - t[0], t[2] - t[0]));
        for (int j = 0; j < 3; j++) {
            glm::vec2 uv;
            if (modelData)
                uv = modelData->uv[index][j];
            else if (normal.y > normal.x && normal.y > normal.z)
                uv = {.5f + t[j].x, .5f + t[j].z};
            else
                uv = {.5f + (normal.x > normal.z ? t[j].z : t[j].x), .5f - t[j].y};
            if (!std::isfinite(uv.x + uv.y))
                uv = {0, 0};
            Vec3 localNormal(0);
            if (modelData)
                localNormal = modelData->normals[index][j];
            else if (mesh.shape == "Sphere")
                localNormal = t[j];
            else if (mesh.shape == "Capsule") {
                // The hemispheres meet a cylindrical middle at y = +/- .2.
                localNormal = t[j] - Vec3(0, glm::clamp(t[j].y, -.2f, .2f), 0);
            } else if (mesh.shape == "Cylinder" && normal.y < 1.e-6f)
                localNormal = Vec3(t[j].x, 0, t[j].z);
            float l2 = glm::dot(localNormal, localNormal);
            auto unit = std::isfinite(l2) && l2 > 1.e-12f ? localNormal / std::sqrt(l2) : glm::normalize(n);
            std::array<float, 8> key{t[j].x, t[j].y, t[j].z, unit.x, unit.y, unit.z, uv.x, uv.y};
            auto [it, added] = lookup.try_emplace(key, uint32_t(data->vertices.size()));
            if (added)
                data->vertices.push_back({t[j], Vec3(1), uv, {}, unit});
            data->indices.push_back(it->second);
        }
    }
    return meshes[mesh.shape] = data;
}
void drawCanvas(Frame &frame, const Scene &scene, float aspect);
Frame compose(const Scene &s, const Camera &cam, const Mat4 &world, float aspect, bool grid, bool indexed,
              const Graphics &graphics, int debug, bool gameUi) {
    std::map<std::pair<const IndexedMesh *, MaterialTextures>, size_t> groups;
    std::map<std::string, glm::uvec3> textures;
    Frame f;
    auto shadowCfg = s.shadows;
    f.scale = graphics.scale;
    f.vsync = graphics.vsync;
    f.post = s.post;
    if (graphics.overrideScene) {
        f.post.hdr = graphics.hdr;
        f.post.exposure = graphics.exposure;
        f.post.bloom = graphics.bloom;
        f.post.ssao = graphics.ao;
        f.post.ssr = graphics.reflections;
        shadowCfg.resolution = graphics.shadowSize;
        shadowCfg.distance = graphics.shadowDistance;
    }
    for (auto &o : s.objects)
        if (s.volumes.contains(o.id) && s.enabled(o.id)) {
            f.post = s.volumes.at(o.id);
            f.post.aa = s.post.aa;
        }
    if (!graphics.post)
        f.post = PostSettings{};
    f.post.aa = graphics.overrideScene ? graphics.aa : s.post.aa;
    if (debug)
        f.post = PostSettings{};
    auto proj = cam.projection(aspect);
    f.projection = {cam.nearPlane, cam.farPlane, 1.f / proj[0][0], 1.f / proj[1][1]};
    f.ortho = cam.orthographic;
    f.vp = cam.vp(world, aspect);
    f.clear = cam.background;
    bool shadows = false;
    Vec3 sun = glm::normalize(Vec3(1, 2, 1)), light(0.7f);
    // Keep the first ten words compatible with the legacy atlas. Follow with
    // a lighting header and 16 words per light, shared by every draw.
    std::vector<std::pair<Mat4, Light>> lights;
    for (auto &o : s.objects)
        if (s.lights.contains(o.id) && s.enabled(o.id))
            lights.emplace_back(s.world(o.id), s.lights.at(o.id));
    float angle = (cam.hour - 6) * glm::pi<float>() / 12;
    float elevation = std::sin(angle);
    Vec3 solar = glm::normalize(Vec3(-.72f * std::cos(angle) - .35f, elevation * .79f, -1));
    float day = glm::smoothstep(-.23f, .38f, elevation);
    if (s.air.sync) {
        auto it = std::find_if(lights.begin(), lights.end(), [](auto &v) { return v.second.type == 0; });
        if (it == lights.end()) {
            lights.emplace_back(Mat4(1), Light{});
            it = lights.end() - 1;
        }
        it->first[2] = glm::vec4(elevation < -.1f ? -solar : solar, 0);
        it->second.intensity *= .04f + day;
        it->second.color *= glm::mix(Vec3(.35, .47, .9), glm::mix(Vec3(1, .42, .18), Vec3(1), day),
                                     glm::smoothstep(-.3f, .03f, elevation));
    }
    if (!lights.empty()) {
        auto &[transform, l] = lights.front();
        sun = glm::normalize(Vec3(transform[2]));
        light = l.color * l.intensity;
        shadows = !indexed && l.shadows && l.type == 0;
    }
    auto scalar = [&](float v) { f.texels.push_back(std::bit_cast<uint32_t>(v)); };
    auto vec = [&](Vec3 v) {
        for (int i = 0; i < 3; i++)
            scalar(v[i]);
    };
    vec(sun);
    vec(Vec3(world[3]));
    vec(light);
    f.texels.push_back(uint32_t(lights.size()));
    Vec3 ambient = s.ambient * (s.air.sync ? .08f + .92f * day : 1.f);
    for (const auto &[id, light] : s.ambientLights)
        if (s.enabled(id))
            ambient += light.color * light.intensity;
    vec(ambient);
    scalar(!indexed || s.environment.empty() ? 0.f : s.environmentPower);
    for (auto &[transform, l] : lights) {
        vec(Vec3(transform[3]));
        scalar(l.range);
        vec(glm::normalize(Vec3(transform[2])));
        f.texels.push_back(l.type);
        vec(glm::max(l.color, Vec3(0)) * std::max(l.intensity, 0.f));
        scalar(glm::cos(glm::radians(std::min(l.inner, l.outer - .05f))));
        scalar(glm::cos(glm::radians(l.outer)));
        f.texels.insert(f.texels.end(), 3, 0);
    }
    scalar(s.air.phase);
    scalar(s.air.haze);
    float fogDensity = s.air.fog;
    for (const auto &[id, fog] : s.fogVolumes)
        if (s.enabled(id)) {
            const float distance = glm::distance(Vec3(world[3]), Vec3(s.world(id)[3]));
            fogDensity += (1.f - glm::smoothstep(0.f, fog.radius, distance)) * fog.density;
        }
    scalar(fogDensity);
    scalar(s.air.base);
    scalar(s.air.height);
    scalar(s.air.falloff);
    scalar(day);
    scalar(cam.hour);
    if (indexed && !s.environment.empty() && s.environmentPower > 0) {
        Assets::texture(s.environment);
        f.background[6] = {s.environment,
                           Sampling{2, 0, 1, graphics.overrideScene ? graphics.textureSize : 8192}};
    }
    f.texels.push_back(debug);
    f.shadowSize = shadowCfg.resolution;
    if (indexed)
        for (size_t i = 0; i < lights.size(); ++i) {
            auto &[transform, l] = lights[i];
            if (l.shadows)
                addShadows(f, cam, world, shadowCfg, l, transform, i);
        }
    decltype(groups) casterGroups;
    if (grid) {
        for (int k = -24; k <= 24; k++)
            for (int j : {0, 1}) {
                Vec3 start{}, end{}, width{};
                start[j * 2] = -24;
                end[j * 2] = 24;
                start[2 - j * 2] = end[2 - j * 2] = float(k);
                width[2 - j * 2] = k ? 0.009f : 0.018f;
                Vec3 color = k ? glm::mix(f.clear, Vec3(.5f), k % 5 ? .21f : .42f)
                               : (j ? Vec3(.21, .41, .69) : Vec3(.75, .26, .23));
                for (auto p :
                     {start - width, start + width, end + width, end + width, end - width, start - width})
                    f.vertices.push_back({p, color});
            }
    }
    std::vector<Tri> casters;
    for (auto &o : s.objects) {
        if (!s.meshes.contains(o.id) || !s.enabled(o.id))
            continue;
        auto model = s.world(o.id);
        const auto &source = s.meshes.at(o.id);
        std::optional<Mesh> fallback;
        if (auto lod = s.lodGroups.find(o.id); lod != s.lodGroups.end() &&
            glm::distance(Vec3(model[3]), Vec3(world[3])) >= lod->second.distance) {
            if (lod->second.farShape == "None") continue;
            fallback = source;
            fallback->shape = lod->second.farShape;
        }
        const auto &mesh = fallback ? *fallback : source;
        auto sampling = mesh.sampling;
        if (graphics.overrideScene) {
            sampling.maxSize = std::min(sampling.maxSize, graphics.textureSize);
            sampling.anisotropy = graphics.anisotropy;
        }
        if (shadows && mesh.shape != "Sprite" && mesh.shape != "Triangle") {
            for (const auto &tri : primitive(mesh.shape)) {
                Tri transformed;
                for (int j = 0; j < 3; ++j)
                    transformed[j] = Vec3(model * glm::vec4(tri[j], 1));
                casters.push_back(transformed);
            }
        }
        if (!f.shadowViews.empty() && mesh.castShadows && mesh.opacity > 0 && mesh.shape != "Sprite" &&
            mesh.shape != "Triangle") {
            auto data = indexedMesh(mesh);
            if (!data->indices.empty()) {
                MaterialTextures keys{};
                if (!mesh.texture.empty())
                    keys[0] = {mesh.texture, sampling};
                auto [it, added] =
                    casterGroups.try_emplace(std::make_pair(data.get(), keys), f.casters.size());
                if (added)
                    f.casters.push_back({data, {}, keys});
                Instance caster;
                caster.model = model;
                caster.surface = {1, 0};
                caster.uvTransform = glm::vec4(mesh.tiling, mesh.offset);
                caster.options = {mesh.opacity, mesh.cutoff, 0, 0};
                f.casters[it->second].instances.push_back(caster);
            }
        }
        if (outside(f.vp * model)) {
            ++f.culled;
            continue;
        }
        ++f.visible;
        glm::uvec3 range{};
        if (indexed && !mesh.texture.empty()) {
            Assets::texture(mesh.texture);
            range.x = ~0u;
        }
        if (!indexed && !mesh.texture.empty()) {
            if (!textures.contains(mesh.texture)) {
                auto &tex = Assets::texture(mesh.texture);
                if (tex.rgba.size() + f.texels.size() > 32 * 1024 * 1024)
                    throw std::runtime_error("Visible textures exceed 128 MiB");
                textures[mesh.texture] = {uint32_t(f.texels.size()), uint32_t(tex.width),
                                          uint32_t(tex.height)};
                f.texels.insert(f.texels.end(), tex.rgba.begin(), tex.rgba.end());
            }
            range = textures.at(mesh.texture);
        }
        auto data = indexedMesh(mesh);
        if (data->indices.empty())
            continue;
        glm::vec2 material{mesh.roughness, mesh.metallic};
        if (mesh.shape == "Sprite" || mesh.shape == "Triangle")
            material.x = -1;
        if (indexed) {
            MaterialTextures keys{};
            keys[6] = f.background[6];
            if (!mesh.texture.empty())
                keys[0] = {mesh.texture, sampling};
            for (unsigned k = 0; k < 5; k++)
                if (!mesh.maps[k].empty()) {
                    Assets::texture(mesh.maps[k]);
                    keys[k + 1] = {mesh.maps[k], sampling, k == 4};
                }
            // Opaque instances can be combined. Transparent objects must keep their depth order.
            size_t index = f.batches.size();
            bool transparent = mesh.blend || mesh.opacity < 1;
            if (transparent) {
                auto clip = f.vp * model[3];
                f.batches.push_back({data, {}, keys, true, clip.w > 0 ? clip.z / clip.w : 0});
            } else {
                auto [it, added] = groups.try_emplace(std::make_pair(data.get(), keys), index);
                if (added)
                    f.batches.push_back({data, {}, keys});
                index = it->second;
            }
            range = {~0u, mesh.maps[0].empty() ? 0u : 1u,
                     (mesh.doubleSided ? 1u : 0u) | (mesh.receiveShadows ? 2u : 0u)};
            f.batches[index].instances.push_back(
                {model, mesh.albedo, range, material, glm::vec4(mesh.tiling, mesh.offset),
                 glm::vec4(mesh.emission, mesh.strength),
                 glm::vec4(mesh.opacity, mesh.cutoff, mesh.normalScale, transparent ? 1.f : 0.f)});
        } else {
            auto basis = glm::mat3(model);
            auto normals = std::abs(glm::determinant(basis)) > 1.e-20f ? glm::transpose(glm::inverse(basis))
                                                                       : glm::mat3(1);
            for (auto idx : data->indices) {
                const auto &v = data->vertices[idx];
                f.vertices.push_back({Vec3(model * glm::vec4(v.position, 1)), mesh.albedo, v.uv, range,
                                      glm::normalize(normals * v.normal), material});
            }
        }
    }
    std::stable_sort(f.batches.begin(), f.batches.end(), [](auto &a, auto &b) {
        if (a.transparent != b.transparent)
            return !a.transparent;
        return a.depth > b.depth;
    });
    if (shadows)
        shadowMap(f, sun, casters);
    if (debug == 3) {
        f.batches.clear();
        f.vertices.clear();
    }
    if (cam.skybox || debug == 3) {
        // Infinite background. A perspective ray field also gives orthographic scenes a horizon.
        float slope = cam.orthographic ? .66f : std::tan(glm::radians(cam.fov) * .5f);
        Vec3 right = glm::normalize(Vec3(world[0])), up = glm::normalize(Vec3(world[1])),
             forward = -glm::normalize(Vec3(world[2]));
        for (glm::vec2 p : {glm::vec2(-1, -1), glm::vec2(3, -1), glm::vec2(-1, 3)}) {
            auto ray = forward + slope * (p.x * aspect * right + p.y * up);
            f.vertices.push_back({ray, {cam.hour, cam.clouds, 0}, p, {}, {}, {-2, 0}});
        }
    }
    if (!grid)
        for (const auto &line : s.hud) drawHud(f, line, aspect);
    if (gameUi && !grid && !debug) drawCanvas(f, s, aspect);
    return f;
}
std::optional<Id> pick(const Scene &s, const Mat4 &vp, glm::vec2 ndc, std::optional<Vec3> eye) {
    float best = 1;
    std::optional<Id> hit;
    for (auto &o : s.objects) {
        if (!s.meshes.contains(o.id) || !s.enabled(o.id))
            continue;
        const auto model = s.world(o.id);
        const auto *shape = &s.meshes.at(o.id).shape;
        if (auto lod = s.lodGroups.find(o.id); eye && lod != s.lodGroups.end() &&
            glm::distance(Vec3(model[3]), *eye) >= lod->second.distance) {
            if (lod->second.farShape == "None") continue;
            shape = &lod->second.farShape;
        }
        auto inv = glm::inverse(vp * model);
        auto unproject = [&](float z) {
            auto p = inv * glm::vec4(ndc, z, 1);
            return Vec3(p) / p.w;
        };
        auto start = unproject(-1), ray = unproject(1) - start;
        for (auto &t : primitive(*shape)) {
            auto a = t[1] - t[0], b = t[2] - t[0], h = glm::cross(ray, b), r = start - t[0];
            float det = glm::dot(a, h);
            if (std::abs(det) < 1.e-8f)
                continue;
            float u = glm::dot(r, h) / det, v = glm::dot(ray, glm::cross(r, a)) / det,
                  d = glm::dot(b, glm::cross(r, a)) / det;
            if (u >= 0 && v >= 0 && u + v <= 1 && d > 0 && d < best) {
                best = d;
                hit = o.id;
            }
        }
    }
    return hit;
}
} // namespace Dov
