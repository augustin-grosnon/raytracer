#ifndef RAYTRACER_MATH_BOUNDS_HPP
#define RAYTRACER_MATH_BOUNDS_HPP

#include "raytracer/Math/Vec3.hpp"

#include <limits>

namespace raytracer
{

struct Bounds
{
    Vec3 lower{std::numeric_limits<float>::infinity()};
    Vec3 upper{-std::numeric_limits<float>::infinity()};

    constexpr auto grow(
        const Vec3& point
    ) -> void
    {
        lower = minimum(lower, point);
        upper = maximum(upper, point);
    }

    constexpr auto grow(
        const Bounds& other
    ) -> void
    {
        lower = minimum(lower, other.lower);
        upper = maximum(upper, other.upper);
    }

    [[nodiscard]] constexpr auto extent() const -> Vec3
    {
        return upper - lower;
    }

    [[nodiscard]] constexpr auto center() const -> Vec3
    {
        return (lower + upper) * 0.5F;
    }

    [[nodiscard]] constexpr auto isEmpty() const -> bool
    {
        return lower.x > upper.x;
    }

    [[nodiscard]] constexpr auto halfArea() const -> float
    {
        if (isEmpty())
        {
            return 0;
        }

        const auto size = extent();
        return (size.x * size.y) + (size.y * size.z) + (size.z * size.x);
    }
};

} // namespace raytracer

#endif // RAYTRACER_MATH_BOUNDS_HPP
