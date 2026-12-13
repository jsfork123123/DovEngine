#pragma once
#include <DovEngine/RHI.hpp>
#include <array>
namespace Dov {
// Orthographic software depth pass for the active directional light.
// The color pass reads the resulting map through the shared storage buffer.
void shadowMap(Frame &, Vec3 sun, std::span<const std::array<Vec3, 3>> casters);
void addShadows(Frame &, const Camera &, const Mat4 &, const ShadowSettings &, const Light &, const Mat4 &,
                size_t);
} // namespace Dov
