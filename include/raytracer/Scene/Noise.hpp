#ifndef RAYTRACER_SCENE_NOISE_HPP
#define RAYTRACER_SCENE_NOISE_HPP

#include "raytracer/Math/Vec3.hpp"

#include <array>
#include <cstdint>

namespace raytracer
{

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct NoiseTable
{
    std::array<Vec3, 256> gradients;
    std::array<std::array<std::uint32_t, 256>, 3> permutations{};
};

[[nodiscard]] auto noiseTable() -> const NoiseTable&;

[[nodiscard]] auto noise(const Vec3& point) -> float;

[[nodiscard]] auto turbulence(const Vec3& point) -> float;

} // namespace raytracer

#endif // RAYTRACER_SCENE_NOISE_HPP
