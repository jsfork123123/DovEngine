#pragma once
#include "Scene.hpp"
#include <memory>
#include <set>
namespace Dov::Script {
using Keys = std::set<std::string>;
struct Diagnostic : std::runtime_error {
    int line;
    Diagnostic(int n, const std::string &msg)
        : std::runtime_error("Line " + std::to_string(n) + " - " + msg), line(n) {}
};
struct Program;
using Code = std::shared_ptr<const Program>;
Code compile(std::string_view text);
std::vector<std::string> completions();
const std::map<std::string, float> &fields(const Code &);
fs::path location(const fs::path &directory, const std::string &filename);
std::string source(const fs::path &directory, const std::string &filename);
std::string starter(const std::string &name);
struct Failure {
    std::string file, event, message;
    Id object;
    int line;
};
using SourceOverrides = std::map<std::string, std::string>;
class World {
    struct State;
    std::unique_ptr<State> state;

  public:
    World();
    ~World();
    void start(Scene &scene, const fs::path &scripts, const SourceOverrides &overrides = {});
    void advance(Scene &scene, float dt, const Keys &down = {}, glm::vec2 mouseDelta = glm::vec2(0));
    void stop(Scene &scene);
    int errors() const;
    const std::vector<Failure> &failures() const;
    size_t callbacks() const;
};
} // namespace Dov::Script
