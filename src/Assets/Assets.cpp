#include <DovEngine/Assets.hpp>
#include <DovEngine/AssetIdentity.hpp>
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <nlohmann/json.hpp>
#include <map>
#include <memory>
#include <algorithm>
#include <cstring>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_MAX_DIMENSIONS 8192
#define STBI_NO_STDIO
#include "stb_image.h"
namespace Dov::Assets {
namespace {
thread_local fs::path root;
thread_local uint64_t epoch{};
thread_local std::map<std::string, Model> models;
thread_local std::map<std::string, Texture> images;
fs::path location(const std::string &name, bool image) {
    auto path = utf8Path(name);
    if (root.empty() || path.has_parent_path() || path.empty() || path == "." || path == ".." ||
        path.has_root_path() || name.find_first_of("\\/:") != std::string::npos)
        throw std::runtime_error("Invalid asset path");
    return root / (image ? "Textures" : "Models") / path;
}
Model decodeModel(const fs::path &path) {
    std::string ext = path.extension().string();
    auto data = read(path);
    if (data.empty() || data.size() > 128 * 1024 * 1024)
        throw std::runtime_error("Expected a model between 1 byte and 128 MiB");
    const auto flags = aiProcess_Triangulate | aiProcess_PreTransformVertices | aiProcess_SortByPType |
                       aiProcess_ValidateDataStructure | aiProcess_FlipUVs;
    std::unique_ptr<const aiScene, decltype(&aiReleaseImport)> s(
        aiImportFileFromMemory(data.data(), static_cast<unsigned>(data.size()), flags,
                               ext.empty() ? "" : ext.c_str() + 1),
        aiReleaseImport);
    if (!s)
        throw std::runtime_error(std::string("Assimp: ") + aiGetErrorString());
    Model out;
    Vec3 low(1.e30f), high(-1.e30f);
    for (unsigned m = 0; m < s->mNumMeshes; m++) {
        auto mesh = s->mMeshes[m];
        for (unsigned j = 0; j < mesh->mNumFaces; j++) {
            auto &face = mesh->mFaces[j];
            if (face.mNumIndices != 3)
                continue;
            if (out.triangles.size() >= 250000)
                throw std::runtime_error("Limit of 250,000 triangles per mesh");
            Tri tri;
            Tri normals{Vec3(0), Vec3(0), Vec3(0)};
            std::array<glm::vec2, 3> uv{};
            for (int i = 0; i < 3; i++) {
                auto k = face.mIndices[i];
                auto &v = mesh->mVertices[k];
                if (!std::isfinite(v.x + v.y + v.z))
                    throw std::runtime_error("Invalid coordinates");
                tri[i] = {v.x, v.y, v.z};
                low = glm::min(low, tri[i]);
                high = glm::max(high, tri[i]);
                if (mesh->HasNormals()) {
                    const auto &n = mesh->mNormals[k];
                    const Vec3 value(n.x, n.y, n.z);
                    const float length2 = glm::dot(value, value);
                    if (std::isfinite(length2) && length2 > 1.e-12f)
                        normals[i] = value / std::sqrt(length2);
                }
                if (mesh->HasTextureCoords(0)) {
                    auto &t = mesh->mTextureCoords[0][k];
                    uv[i] = {t.x, t.y};
                }
            }
            out.triangles.push_back(tri);
            out.uv.push_back(uv);
            out.normals.push_back(normals);
        }
    }
    Vec3 size = high - low;
    float extent = std::max({size.x, size.y, size.z});
    if (out.triangles.empty() || extent <= 0 || !std::isfinite(extent))
        throw std::runtime_error("No usable triangles");
    for (auto &t : out.triangles)
        for (auto &p : t)
            p = (p - (low + high) * .5f) / extent;
    return out;
}
Texture decodeTexture(const fs::path &path) {
    Texture t;
    if(fs::file_size(path)>320u*1024*1024)throw std::runtime_error("Texture file exceeds 320 MiB");
    auto data=read(path);
    int channels=0;
    auto bytes=reinterpret_cast<const stbi_uc *>(data.data());
    if(stbi_is_hdr_from_memory(bytes,int(data.size()))){
        std::unique_ptr<float,decltype(&stbi_image_free)> fp(
            stbi_loadf_from_memory(bytes,int(data.size()),&t.width,&t.height,&channels,4),stbi_image_free);
        if(!fp)throw std::runtime_error("Damaged HDR texture");
        t.radiance.reserve(size_t(t.width)*t.height);
        t.rgba.reserve(size_t(t.width)*t.height);
        for(int i=0;i<t.width*t.height;i++){
            auto rgb=glm::clamp(Vec3(fp.get()[4*i],fp.get()[4*i+1],fp.get()[4*i+2]),0.f,65504.f);
            t.radiance.emplace_back(rgb,1.f);
            t.rgba.push_back(glm::packUnorm4x8(glm::vec4(glm::pow(rgb,Vec3(1.f/2.2f)),1)));
        }
        return t;
    }
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(data.data()), int(data.size()), &t.width,
                              &t.height, &channels, 4),
        stbi_image_free);
    if (!pixels)
        throw std::runtime_error("Unsupported or damaged texture (max 8192 px per dimension)");
    t.rgba.resize(t.width * t.height);
    std::memcpy(t.rgba.data(), pixels.get(), t.rgba.size() * 4);
    return t;
}
} // namespace
uint64_t revision(){return epoch;}
void use(const fs::path &dir) {
    ++epoch;
    AssetIdentity::invalidate();
    models.clear();
    images.clear();
    root = fs::absolute(dir);
}
const Model &model(const std::string &file) {
    if (!models.contains(file))
        models.emplace(file, decodeModel(AssetIdentity::resolve(root/"Models",file)));
    return models.at(file);
}
const Texture &texture(const std::string &file) {
    if (!images.contains(file))
        images.emplace(file, decodeTexture(AssetIdentity::resolve(root/"Textures",file)));
    return images.at(file);
}
std::string importFile(const fs::path &src, bool image) {
    auto u8 = src.filename().u8string();
    std::string name(u8.begin(), u8.end());
    auto dest = location(name, image);
    if (fs::exists(dest) && !fs::equivalent(src, dest)) {
        name = uuid().substr(0, 8) + "_" + name;
        dest = location(name, image);
    }
    if (!fs::is_regular_file(src) || fs::file_size(src) > (image?320u:128u) * 1024 * 1024)
        throw std::runtime_error("Invalid or oversized asset file");
    auto copy = [&] {
        if (!fs::exists(dest)) {
            fs::create_directories(dest.parent_path());
            fs::copy_file(src, dest);
        }
    };
    if (image) {
        auto value = decodeTexture(src);
        copy();
        images[name] = std::move(value);
    } else {
        auto value = decodeModel(src);
        copy();
        models[name] = std::move(value);
    }
    ++epoch;
    auto meta = dest;
    meta += ".meta";
    if (!fs::exists(meta))
        write(meta, nlohmann::json{{"uuid", uuid()}, {"kind", image ? "texture" : "model"}}.dump(2));
    return name;
}
void material(const fs::path &file, Vec3 color, const std::string &image, float roughness, float metallic) {
    write(file, nlohmann::json{{"version", 1},
                               {"albedo", {color.x, color.y, color.z}},
                               {"texture", image},
                               {"roughness", roughness},
                               {"metallic", metallic}}
                    .dump(2));
}
std::pair<Vec3, std::string> material(const fs::path &file, glm::vec2 *surface) {
    auto j = nlohmann::json::parse(read(file));
    auto &c = j.at("albedo");
    auto name = j.at("texture").get<std::string>();
    if (j.at("version") != 1)
        throw std::runtime_error("Invalid material format");
    if (surface)
        *surface = {j.value("roughness", .68f), j.value("metallic", 0.f)};
    if (!name.empty())
        texture(name);
    return {{c.at(0), c.at(1), c.at(2)}, name};
}
} // namespace Dov::Assets
