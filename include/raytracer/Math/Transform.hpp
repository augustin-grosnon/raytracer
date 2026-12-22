#ifndef RAYTRACER_MATH_TRANSFORM_HPP
#define RAYTRACER_MATH_TRANSFORM_HPP

#include "raytracer/Math/Vec3.hpp"

namespace raytracer
{

struct Transform
{
    Vec3 x{1, 0, 0};
    Vec3 y{0, 1, 0};
    Vec3 z{0, 0, 1};
    Vec3 translation;

    [[nodiscard]] static auto translate(const Vec3& offset) -> Transform;

    [[nodiscard]] static auto scale(const Vec3& factors) -> Transform;

    [[nodiscard]] static auto rotate(const Vec3& axis, float degrees) -> Transform;

    [[nodiscard]] constexpr auto vector(
        const Vec3& value
    ) const -> Vec3
    {
        return (x * value.x) + (y * value.y) + (z * value.z);
    }

    [[nodiscard]] constexpr auto point(
        const Vec3& value
    ) const -> Vec3
    {
        return vector(value) + translation;
    }

    [[nodiscard]] constexpr auto transposedVector(
        const Vec3& value
    ) const -> Vec3
    {
        return {dot(x, value), dot(y, value), dot(z, value)};
    }

    [[nodiscard]] constexpr auto determinant() const -> float
    {
        return dot(x, cross(y, z));
    }

    [[nodiscard]] auto inverse() const -> Transform;
};

[[nodiscard]] auto operator*(const Transform& outer, const Transform& inner) -> Transform;

} // namespace raytracer

#endif // RAYTRACER_MATH_TRANSFORM_HPP
