#ifndef RAYTRACER_CPU_LIGHTSAMPLING_HPP
#define RAYTRACER_CPU_LIGHTSAMPLING_HPP

#include "raytracer/Cpu/LightChoice.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <optional>

namespace raytracer
{

struct LightSample
{
    Vec3 direction;
    float distance = 0;
    Vec3 radiance;
    float density = 0;
};

[[nodiscard]] auto sampleLight(const PreparedScene& prepared, const Vec3& from, Sampler& sampler)
    -> std::optional<LightSample>;

[[nodiscard]] auto sampleLight(
    const PreparedScene& prepared, const LightChoice& choice, const Vec3& from, Sampler& sampler
) -> std::optional<LightSample>;

[[nodiscard]] auto lightDensity(
    const PreparedScene& prepared, const Vec3& from, const Vec3& direction, const Surface& surface
) -> float;

[[nodiscard]] auto
environmentDensity(const PreparedScene& prepared, const Vec3& from, const Vec3& direction) -> float;

} // namespace raytracer

#endif // RAYTRACER_CPU_LIGHTSAMPLING_HPP
