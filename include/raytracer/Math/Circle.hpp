#ifndef RAYTRACER_MATH_CIRCLE_HPP
#define RAYTRACER_MATH_CIRCLE_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>
#include <numbers>

namespace raytracer
{

// ! turn must be between 0 and 1. The error stays below 4e-7, and it is much faster than std::sin.
[[nodiscard]] constexpr auto pointOnCircle(
    float turn
) -> Vec2
{
    const auto quarter = static_cast<std::int32_t>((turn * 8) + 1) / 2;
    const auto angle = ((turn * 4) - static_cast<float>(quarter)) * (std::numbers::pi_v<float> / 2);
    const auto square = angle * angle;
    const auto sine = angle * (1 - (square / 6 * (1 - (square / 20 * (1 - (square / 42))))));
    const auto cosine =
        1 - (square / 2 * (1 - (square / 12 * (1 - (square / 30 * (1 - (square / 56)))))));
    const auto isSwapped = (quarter & 1) != 0;
    const auto x = isSwapped ? sine : cosine;
    const auto y = isSwapped ? cosine : sine;

    return {
        .x = ((quarter + 1) & 2) != 0 ? -x : x,
        .y = (quarter & 2) != 0 ? -y : y,
    };
}

} // namespace raytracer

#endif // RAYTRACER_MATH_CIRCLE_HPP
