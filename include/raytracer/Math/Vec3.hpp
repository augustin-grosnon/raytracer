#ifndef RAYTRACER_MATH_VEC3_HPP
#define RAYTRACER_MATH_VEC3_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace raytracer
{

struct Vec2
{
    float x = 0;
    float y = 0;
};

struct Vec4
{
    float x = 0;
    float y = 0;
    float z = 0;
    float w = 0;
};

struct Vec3
{
    float x = 0;
    float y = 0;
    float z = 0;

    constexpr Vec3() = default;

    explicit constexpr Vec3(
        float value
    )
        : x(value)
        , y(value)
        , z(value)
    {
    }

    constexpr Vec3(
        float xValue, float yValue, float zValue
    )
        : x(xValue)
        , y(yValue)
        , z(zValue)
    {
    }

    [[nodiscard]] constexpr auto operator[](
        std::size_t axis
    ) const -> float
    {
        if (axis == 0)
        {
            return x;
        }

        return axis == 1 ? y : z;
    }

    constexpr auto operator+=(
        const Vec3& other
    ) -> Vec3&
    {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    constexpr auto operator*=(
        const Vec3& other
    ) -> Vec3&
    {
        x *= other.x;
        y *= other.y;
        z *= other.z;
        return *this;
    }

    constexpr auto operator*=(
        float scale
    ) -> Vec3&
    {
        x *= scale;
        y *= scale;
        z *= scale;
        return *this;
    }

    friend constexpr auto operator==(const Vec3&, const Vec3&) -> bool = default;
};

[[nodiscard]] constexpr auto operator+(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

[[nodiscard]] constexpr auto operator-(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

[[nodiscard]] constexpr auto operator-(
    const Vec3& a
) -> Vec3
{
    return {-a.x, -a.y, -a.z};
}

[[nodiscard]] constexpr auto operator*(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

[[nodiscard]] constexpr auto operator*(
    const Vec3& a, float scale
) -> Vec3
{
    return {a.x * scale, a.y * scale, a.z * scale};
}

[[nodiscard]] constexpr auto operator*(
    float scale, const Vec3& a
) -> Vec3
{
    return a * scale;
}

[[nodiscard]] constexpr auto operator/(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {a.x / b.x, a.y / b.y, a.z / b.z};
}

[[nodiscard]] constexpr auto operator/(
    const Vec3& a, float divisor
) -> Vec3
{
    return a * (1.0F / divisor);
}

[[nodiscard]] constexpr auto dot(
    const Vec3& a, const Vec3& b
) -> float
{
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

[[nodiscard]] constexpr auto cross(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x)};
}

[[nodiscard]] inline auto length(
    const Vec3& a
) -> float
{
    return std::sqrt(dot(a, a));
}

[[nodiscard]] inline auto normalize(
    const Vec3& a
) -> Vec3
{
    return a / length(a);
}

[[nodiscard]] constexpr auto minimum(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}

[[nodiscard]] constexpr auto maximum(
    const Vec3& a, const Vec3& b
) -> Vec3
{
    return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}

[[nodiscard]] constexpr auto largest(
    const Vec3& a
) -> float
{
    return std::max({a.x, a.y, a.z});
}

[[nodiscard]] inline auto largestMagnitude(
    const Vec3& a
) -> float
{
    return std::max({std::abs(a.x), std::abs(a.y), std::abs(a.z)});
}

[[nodiscard]] constexpr auto luminance(
    const Vec3& color
) -> float
{
    return dot(color, {0.2126F, 0.7152F, 0.0722F});
}

[[nodiscard]] constexpr auto reflect(
    const Vec3& direction, const Vec3& normal
) -> Vec3
{
    return direction - (normal * (2 * dot(direction, normal)));
}

} // namespace raytracer

#endif // RAYTRACER_MATH_VEC3_HPP
