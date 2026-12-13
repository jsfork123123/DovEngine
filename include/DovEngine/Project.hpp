#pragma once
#include "Scene.hpp"
namespace Dov {
struct Project {
    fs::path file;
    std::string name, api = "Vulkan", profile = "Standard", entry = "Assets/Scenes/Main.dovscene";
    fs::path root() const { return file.parent_path(); }
    fs::path mainScene() const { return root() / utf8Path(entry); }
    Scene load() const;
    void save() const;
    static Project open(const fs::path &file);
    static Project create(const fs::path &base, std::string name, std::string type, std::string api = "Vulkan",
                          std::string profile = "Standard");
    Project duplicate(const fs::path &base, std::string newName) const;
    static Scene sample(std::string type);
};
} // namespace Dov
