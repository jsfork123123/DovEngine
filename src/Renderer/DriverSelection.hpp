#pragma once
#include <DovEngine/Core.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <optional>
#include <vector>

namespace Dov::Drivers {
using Json = nlohmann::json;
struct Adapter {
    std::string name;
    uint32_t vendor{}, device{}, version{}, api{};
    int rank{}; // Discrete 3, integrated 2, other 1.
    bool operator==(const Adapter &) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Adapter, name, vendor, device, version, api, rank)
struct Driver {
    std::string path, stamp;
    bool operator==(const Driver &) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Driver, path, stamp)
struct Choice {
    Driver driver;
    Adapter gpu;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Choice, driver, gpu)
struct Cache {
    std::string hardware;
    std::vector<Driver> inventory;
    Choice choice;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Cache, hardware, inventory, choice)
inline std::string utf8(const fs::path &path) {
    auto u = path.u8string();
    return {u.begin(), u.end()};
}
inline std::optional<fs::path> library(const fs::path &file) {
    if (file.extension() != ".json" || !fs::is_regular_file(file) || fs::file_size(file) > 1024 * 1024)
        return {};
    auto doc = Json::parse(read(file), nullptr, false);
    if (!doc.is_object() || !doc.contains("ICD") || !doc["ICD"].is_object())
        return {};
    auto &icd = doc["ICD"];
    if (!icd.contains("library_path") || !icd["library_path"].is_string() || !icd.contains("api_version") ||
        !icd["api_version"].is_string())
        return {};
    auto name = icd["library_path"].get<std::string>();
    if (name.empty() || name.find('\0') != std::string::npos)
        return {};
    auto dll = utf8Path(name);
    if (dll.is_relative())
        dll = file.parent_path() / dll;
    if (!fs::is_regular_file(dll))
        return {};
    return fs::canonical(dll);
}
// Never probe a path obtained only from the writable cache. Inventory comes
// from installed display drivers. Revalidate even on an exact cache hit.
template <class Probe, class Discover>
Choice select(Probe probe, Discover discover, const std::string &hardware, Cache &cache) {
    Choice best{{}, probe(Driver{})};
    std::vector<Driver> inventory;
    if (best.gpu.rank < 3) {
        inventory = discover();
        auto order = inventory;
        if (cache.hardware == hardware && cache.inventory == inventory) {
            auto it = std::find(order.begin(), order.end(), cache.choice.driver);
            if (it != order.end())
                std::rotate(order.begin(), it, it + 1);
        }
        for (const auto &candidate : order) {
            auto gpu = probe(candidate);
            if (gpu.rank > best.gpu.rank)
                best = {candidate, gpu};
            if (best.gpu.rank == 3)
                break;
        }
    }
    cache = {hardware, inventory, best};
    return best;
}
} // namespace Dov::Drivers
