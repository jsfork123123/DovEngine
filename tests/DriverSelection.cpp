#include "../src/Renderer/DriverSelection.hpp"
#include <iostream>
using namespace Dov;
using namespace Dov::Drivers;
static void check(bool valid, const char *why) {
    if (!valid)
        throw std::runtime_error(why);
}
int main() {
    Cache cache;
    Adapter dedicated{"Discrete", 100, 1, 10, 1, 3}, integrated{"Integrated", 200, 2, 20, 1, 2};
    Adapter standard = dedicated;
    std::vector<Driver> inventory{{"broken", "1"}, {"discrete", "1"}, {"integrated", "1"}};
    std::vector<std::string> calls;
    bool broken = false;
    int scans = 0;
    auto run = [&](std::string hardware = "pc") {
        calls.clear();
        return Drivers::select(
            [&](const Driver &d) {
                calls.push_back(d.path);
                if (d.path.empty())
                    return standard;
                if (d.path == "discrete" && !broken)
                    return dedicated;
                if (d.path == "integrated")
                    return integrated;
                return Adapter{};
            },
            [&] {
                ++scans;
                return inventory;
            },
            hardware, cache);
    };
    check(run().gpu == dedicated && scans == 0 && calls.size() == 1, "Standard first");
    standard = integrated;
    check(run().gpu == dedicated && calls.size() == 3, "Missing discrete adapter");
    cache = Json::parse(Json(cache).dump()).get<Cache>();
    check(run().gpu == dedicated && calls.size() == 2 && calls[0].empty(), "Cache revalidation");
    dedicated.version++;
    inventory[1].stamp = "2";
    check(run().gpu.version == 11 && calls[1] == "broken", "Driver update");
    check(run("new").gpu == dedicated && calls[1] == "broken", "Hardware change");
    cache.choice.driver = {"unregistered", "1"};
    check(run("new").gpu == dedicated && calls[1] == "broken", "Untrusted cached path");
    broken = true;
    check(run("new").driver.path.empty() && cache.choice.gpu == integrated, "Retain system integrated");
    standard = {};
    check(run().driver.path == "integrated", "Integrated manifest fallback");
    inventory.clear();
    check(run().gpu.rank == 0 && cache.choice.driver.path.empty(), "Removed drivers");
    auto dir = fs::temp_directory_path() / uuid();
    auto file = dir / "test.json";
    write(file, "{");
    check(!library(file), "Malformed manifest");
    write(file, R"({"layer":{}})");
    check(!library(file), "Layer is not an ICD");
    write(file, R"({"ICD":{"api_version":"1.0.0","library_path":"mock.dll"}})");
    check(!library(file), "Missing library");
    write(dir / "mock.dll", "fixture");
    check(library(file) == fs::canonical(dir / "mock.dll"), "Relative library");
    fs::remove_all(dir);
    std::cout << "Driver policy, cache and manifest checks passed\n";
}
