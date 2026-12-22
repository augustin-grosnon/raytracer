#ifndef RAYTRACER_CPU_LIGHTCHOICE_HPP
#define RAYTRACER_CPU_LIGHTCHOICE_HPP

#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <cstddef>
#include <optional>

namespace raytracer
{

struct LightChoice
{
    std::size_t index = 0;
    float probability = 1;
};

[[nodiscard]] auto chooseLight(const PreparedScene& prepared, const Vec3& from, Sampler& sampler)
    -> std::optional<LightChoice>;

[[nodiscard]] auto
lightProbability(const PreparedScene& prepared, std::size_t index, const Vec3& from) -> float;

} // namespace raytracer

#endif // RAYTRACER_CPU_LIGHTCHOICE_HPP
