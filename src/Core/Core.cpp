#include <DovEngine/Core.hpp>
#include <iostream>
#include <fstream>
#include <random>
#include <mutex>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif
namespace Dov {
Id uuid() {
    static thread_local std::mt19937_64 rng([] {
        std::random_device d;
        return (uint64_t(d()) << 32) ^ d();
    }());
    std::string id = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
    for (auto &c : id) {
        if (c == 'x')
            c = "0123456789abcdef"[rng() & 15];
        else if (c == 'y')
            c = "89ab"[rng() & 3];
    }
    return id;
}
static std::mutex logLock;
static std::function<void(std::string)> listener;
void setLogSink(std::function<void(std::string)> sink) {
    std::lock_guard guard(logLock);
    listener = std::move(sink);
}
void log(std::string_view message) {
    std::function<void(std::string)> send;
    {
        std::lock_guard guard(logLock);
        std::clog << "[Dov] " << message << std::endl;
        send = listener;
    }
    if (send)
        send(std::string(message));
}
std::string read(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot open " + file.string());
    return {std::istreambuf_iterator<char>(in), {}};
}
void write(const fs::path &file, std::string_view data) {
    if (file.has_parent_path())
        fs::create_directories(file.parent_path());
    auto tmp = file;
    tmp += "." + uuid() + ".tmp";
    try {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(tmp, std::ios::binary);
        out.write(data.data(), data.size());
        out.close();
#ifdef _WIN32
        if (!MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::system_error(GetLastError(), std::system_category(), "Save project");
#else
        fs::rename(tmp, file);
#endif
    } catch (...) {
        std::error_code ec;
        fs::remove(tmp, ec);
        throw;
    }
}
Mat4 Camera::projection(float a) const {
    if (!(a > 0 && nearPlane > 0 && farPlane > nearPlane && orthoSize > 0 && fov > 0 && fov < 179))
        throw std::runtime_error("Invalid camera");
    if (orthographic)
        return glm::orthoRH_NO(-orthoSize * a, orthoSize * a, -orthoSize, orthoSize, nearPlane, farPlane);
    return glm::perspectiveRH_NO(glm::radians(fov), a, nearPlane, farPlane);
}
} // namespace Dov
