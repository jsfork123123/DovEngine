#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <functional>
namespace Dov {
namespace fs = std::filesystem;
using Vec3 = glm::vec3;
using Mat4 = glm::mat4;
using Id = std::string;
Id uuid();
inline fs::path utf8Path(std::string_view s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}
void log(std::string_view message);
void setLogSink(std::function<void(std::string)> sink);
std::string read(const fs::path &file);
void write(const fs::path &file, std::string_view data);
struct Transform {
    Vec3 position{0}, rotation{0}, scale{1};
    Mat4 orientation() const { return glm::mat4_cast(glm::quat(glm::radians(rotation))); }
    Mat4 matrix() const {
        return glm::translate(Mat4(1), position) * orientation() * glm::scale(Mat4(1), scale);
    }
    Vec3 forward() const { return -Vec3(orientation()[2]); }
};
struct Camera {
    float fov = 55, nearPlane = 0.05f, farPlane = 500, orthoSize = 6;
    bool orthographic = false;
    Vec3 background{0.075f, 0.10f, 0.15f};
    bool skybox = true;
    float hour = 14.0f, clouds = .52f;
    Mat4 projection(float aspect) const;
    Mat4 vp(const Mat4 &world, float aspect) const { return projection(aspect) * glm::inverse(world); }
};
} // namespace Dov
