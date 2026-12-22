#ifndef RAYTRACER_CPU_TEXTURES_HPP
#define RAYTRACER_CPU_TEXTURES_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <array>
#include <cstdint>

namespace raytracer
{

[[nodiscard]] auto linearChannels() -> const std::array<float, 256>&;

[[nodiscard]] auto
textureColor(const Scene& scene, std::uint32_t texture, const Vec2& uv, const Vec3& point) -> Vec3;

[[nodiscard]] auto mappedNormal(const Scene& scene, std::uint32_t image, const Vec2& uv) -> Vec3;

[[nodiscard]] auto environmentColor(const Environment& environment, const Vec3& direction) -> Vec3;

[[nodiscard]] auto environmentTexel(Extent size, float rotation, const Vec3& direction)
    -> std::uint32_t;

} // namespace raytracer

#endif // RAYTRACER_CPU_TEXTURES_HPP
