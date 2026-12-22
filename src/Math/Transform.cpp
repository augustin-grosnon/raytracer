#include "raytracer/Math/Transform.hpp"

#include "raytracer/Math/Vec3.hpp"

#include <cmath>
#include <numbers>

namespace raytracer
{

auto Transform::translate(
    const Vec3& offset
) -> Transform
{
    return {.translation = offset};
}

auto Transform::scale(
    const Vec3& factors
) -> Transform
{
    return {.x = {factors.x, 0, 0}, .y = {0, factors.y, 0}, .z = {0, 0, factors.z}};
}

auto Transform::rotate(
    const Vec3& axis, float degrees
) -> Transform
{
    const auto unit = normalize(axis);
    const auto radians = degrees * std::numbers::pi_v<float> / 180;
    const auto cosine = std::cos(radians);
    const auto sine = std::sin(radians);

    const auto turn = [&](const Vec3& vector) -> Vec3 {
        return (vector * cosine) + (cross(unit, vector) * sine) +
               (unit * (dot(unit, vector) * (1 - cosine)));
    };

    return {.x = turn({1, 0, 0}), .y = turn({0, 1, 0}), .z = turn({0, 0, 1})};
}

auto Transform::inverse() const -> Transform
{
    const auto scale = 1 / determinant();
    const auto rowX = cross(y, z) * scale;
    const auto rowY = cross(z, x) * scale;
    const auto rowZ = cross(x, y) * scale;

    Transform result{
        .x = {rowX.x, rowY.x, rowZ.x},
        .y = {rowX.y, rowY.y, rowZ.y},
        .z = {rowX.z, rowY.z, rowZ.z},
    };
    result.translation = -result.vector(translation);

    return result;
}

auto operator*(
    const Transform& outer, const Transform& inner
) -> Transform
{
    return {
        .x = outer.vector(inner.x),
        .y = outer.vector(inner.y),
        .z = outer.vector(inner.z),
        .translation = outer.point(inner.translation),
    };
}

} // namespace raytracer
