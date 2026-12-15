#include <DovEngine/AssetIdentity.hpp>
#include <nlohmann/json.hpp>
#include <map>
#include <algorithm>

namespace Dov::AssetIdentity {
namespace {
using Json = nlohmann::json;
std::string utf8(const fs::path &path) {
    auto u8 = path.generic_u8string();
    return {u8.begin(), u8.end()};
}
fs::path relativeWithin(const fs::path &root, const fs::path &path) {
    auto rel = fs::weakly_canonical(path).lexically_relative(fs::weakly_canonical(root));
    if (rel.empty() || rel == "." || rel.has_root_path() || *rel.begin() == "..")
        throw std::runtime_error("Asset must stay inside its asset folder");
    return rel;
}
Json metadata(const fs::path &file) {
    auto path = sidecar(file);
    if (!fs::exists(path))
        return Json{{"uuid", uuid()}};
    if (fs::is_symlink(path))
        throw std::runtime_error("Linked asset metadata is unsupported");
    auto data = Json::parse(read(path));
    if (!data.is_object() || data.value("uuid", std::string{}).empty())
        throw std::runtime_error("Invalid asset metadata");
    return data;
}
struct Index {
    std::map<std::string, fs::path, std::less<>> ids, aliases;
};
thread_local std::map<fs::path, Index> indexes;
const Index &index(const fs::path &root) {
    if (auto old = indexes.find(root); old != indexes.end())
        return old->second;
    Index out;
    if (fs::is_directory(root))
        for (auto &entry : fs::recursive_directory_iterator(root)) {
            auto path = entry.path();
            if (entry.is_symlink() || !entry.is_regular_file() || path.extension() != ".meta")
                continue;
            auto file = path;
            file.replace_extension();
            if (!fs::is_regular_file(file) || fs::is_symlink(file))
                continue;
            try {
                auto data = metadata(file);
                auto add = [&](auto &pool, const std::string &key) {
                    auto [it, inserted] = pool.try_emplace(key, file);
                    // Ambiguous copied metadata must never resolve to the wrong file.
                    if (!inserted && it->second != file)
                        it->second.clear();
                };
                add(out.ids, data.at("uuid").get<std::string>());
                for (auto &alias : data.value("aliases", std::vector<std::string>{}))
                    add(out.aliases, alias);
            } catch (const std::exception &) {
                // A malformed unrelated sidecar must not hide valid assets.
            }
        }
    return indexes.emplace(root, std::move(out)).first->second;
}
} // namespace
fs::path sidecar(fs::path file) {
    file += ".meta";
    return file;
}
void invalidate() {
    indexes.clear();
}
fs::path resolve(const fs::path &directory, std::string_view reference) {
    if (reference.empty() || reference.find('\0') != reference.npos)
        throw std::runtime_error("Invalid asset reference");
    auto root = fs::absolute(directory).lexically_normal();
    auto checked = [&](const fs::path &file) {
        if (file.empty() || !fs::is_regular_file(file) || fs::is_symlink(file))
            throw std::runtime_error("Missing or ambiguous asset " + std::string(reference));
        relativeWithin(root, file);
        return file;
    };
    if (reference.starts_with("asset:")) {
        const auto &ids = index(root).ids;
        auto id = ids.find(reference.substr(6));
        return checked(id == ids.end() ? fs::path{} : id->second);
    }
    std::string normalized(reference);
    std::ranges::replace(normalized, '\\', '/');
    auto name = utf8Path(normalized);
    if (name.has_root_path() || normalized.find(':') != normalized.npos)
        throw std::runtime_error("Invalid asset path");
    for (auto &part : name)
        if (part == ".." || part == ".")
            throw std::runtime_error("Invalid asset path");
    auto file = root / name;
    if (fs::is_regular_file(file))
        return checked(file);
    const auto &aliases = index(root).aliases;
    auto alias = aliases.find(normalized);
    return checked(alias == aliases.end() ? fs::path{} : alias->second);
}
std::string reference(const fs::path &directory, const fs::path &file) {
    relativeWithin(directory, file);
    if (!fs::is_regular_file(file) || fs::is_symlink(file))
        throw std::runtime_error("Select a regular asset");
    auto data = metadata(file);
    if (!fs::exists(sidecar(file)))
        write(sidecar(file), data.dump(2));
    invalidate();
    return "asset:" + data.at("uuid").get<std::string>();
}
void move(const fs::path &directory, const fs::path &from, const fs::path &to) {
    auto old = relativeWithin(directory, from);
    relativeWithin(directory, to);
    if (!fs::is_regular_file(from) || fs::is_symlink(from) || fs::exists(to) || fs::is_symlink(to) ||
        fs::exists(sidecar(to)) || fs::is_symlink(sidecar(to)) || !fs::is_directory(to.parent_path()))
        throw std::runtime_error("Cannot move asset to that path");
    if (from.extension() != to.extension())
        throw std::runtime_error("Keep the asset extension");
    auto data = metadata(from);
    auto aliases = data.value("aliases", std::vector<std::string>{});
    auto alias = utf8(old);
    if (std::ranges::find(aliases, alias) == aliases.end())
        aliases.push_back(alias);
    data["aliases"] = aliases;
    // Prepare the sidecar first. If rename fails the original asset and metadata remain intact.
    write(sidecar(to), data.dump(2));
    try {
        fs::rename(from, to);
    } catch (...) {
        std::error_code ec;
        fs::remove(sidecar(to), ec);
        throw;
    }
    std::error_code ec;
    fs::remove(sidecar(from), ec);
    invalidate();
}
} // namespace Dov::AssetIdentity
