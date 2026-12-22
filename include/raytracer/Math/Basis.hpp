#ifndef RAYTRACER_MATH_BASIS_HPP
#define RAYTRACER_MATH_BASIS_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cmath>

namespace raytracer
{

struct Basis
{
    Vec3 tangent;
    Vec3 bitangent;
    Vec3 normal;

    // * branchless basis, from Duff et al. 2017.
    [[nodiscard]] static auto around(
        const Vec3& normal
    ) -> Basis
    {
        const auto sign = std::copysign(1.0F, normal.z);
        const auto a = -1.0F / (sign + normal.z);
        const auto b = normal.x * normal.y * a;

        return {
            .tangent = {1 + (sign * normal.x * normal.x * a), sign * b, -sign * normal.x},
            .bitangent = {b, sign + (normal.y * normal.y * a), -normal.y},
            .normal = normal,
        };
    }

    [[nodiscard]] constexpr auto toWorld(
        const Vec3& local
    ) const -> Vec3
    {
        return (tangent * local.x) + (bitangent * local.y) + (normal * local.z);
    }

    [[nodiscard]] constexpr auto toLocal(
        const Vec3& world
    ) const -> Vec3
    {
        return {dot(world, tangent), dot(world, bitangent), dot(world, normal)};
    }
};

} // namespace raytracer

#endif // RAYTRACER_MATH_BASIS_HPP
