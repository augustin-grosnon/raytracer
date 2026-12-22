#ifndef RAYTRACER_MATH_RAY_HPP
#define RAYTRACER_MATH_RAY_HPP

#include "raytracer/Math/Vec3.hpp"

namespace raytracer
{

struct Ray
{
    Vec3 origin;
    Vec3 direction;

    [[nodiscard]] constexpr auto at(
        float distance
    ) const -> Vec3
    {
        return origin + (direction * distance);
    }
};

} // namespace raytracer

#endif // RAYTRACER_MATH_RAY_HPP
