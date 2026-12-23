#include "raytracer/Render/CameraRays.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>

namespace raytracer
{

auto CameraRays::from(
    const Camera& camera, Extent size
) -> CameraRays
{
    const auto toTarget = camera.target - camera.position;
    const auto focus = camera.focusDistance > 0 ? camera.focusDistance : length(toTarget);
    const auto forward = normalize(toTarget);
    const auto side = cross(forward, camera.up);
    const auto right = dot(side, side) < 1e-12F ? Basis::around(forward).tangent : normalize(side);
    const auto up = cross(right, forward);

    const auto width = static_cast<float>(size.width);
    const auto height = static_cast<float>(size.height);
    const auto halfAngle = camera.fieldOfView * std::numbers::pi_v<float> / 360;
    const auto planeHeight = 2 * focus * std::tan(halfAngle);
    const auto pixel = planeHeight / height;

    return {
        .origin = camera.position,
        .corner = (forward * focus) - (right * (pixel * width / 2)) + (up * (planeHeight / 2)),
        .stepX = right * pixel,
        .stepY = up * -pixel,
        .lensX = right * (camera.aperture / 2),
        .lensY = up * (camera.aperture / 2),
        .blades = static_cast<std::uint32_t>(camera.blades),
        .cutShare = camera.cut / focus,
    };
}

auto CameraRays::through(
    const Vec2& pixel, const Vec2& lens
) const -> Ray
{
    const auto shift = shiftOnLens(lens);
    const auto toFocus = corner + (stepX * pixel.x) + (stepY * pixel.y) - shift;

    return {
        .origin = origin + shift + (toFocus * cutShare),
        .direction = normalize(toFocus),
    };
}

auto CameraRays::towards(
    const Vec3& point, const Vec2& lens, Extent size
) const -> std::optional<View>
{
    const auto shift = shiftOnLens(lens);
    const auto forward = normalize(cross(stepX, stepY));
    const auto offset = point - origin - shift;
    const auto depth = dot(offset, forward);

    const auto focus = dot(corner, forward);
    const auto cut = cutShare * focus;

    if (!(depth > cut))
    {
        return std::nullopt;
    }

    const auto onPlane = (offset * (focus / depth)) - corner + shift;
    const auto x = dot(onPlane, stepX) / dot(stepX, stepX);
    const auto y = dot(onPlane, stepY) / dot(stepY, stepY);

    const auto isInside = x >= 0 && y >= 0 && x < static_cast<float>(size.width) &&
                          y < static_cast<float>(size.height);

    if (!isInside)
    {
        return std::nullopt;
    }

    const auto distance = length(offset);
    const auto area = length(stepX) * length(stepY);

    return View{
        .pixel = (static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width)) +
                 static_cast<std::size_t>(x),
        .origin = origin + shift + (offset * (cut / depth)),
        .weight = focus * focus * distance / (area * depth * depth * depth),
    };
}

auto CameraRays::project(
    const Vec3& point
) const -> std::optional<Vec2>
{
    const auto forward = cross(stepX, stepY);
    const auto offset = point - origin;
    const auto share = dot(offset, forward) / dot(corner, forward);

    if (!(share > cutShare))
    {
        return std::nullopt;
    }

    const auto onPlane = (offset / share) - corner;

    return Vec2{
        .x = dot(onPlane, stepX) / dot(stepX, stepX),
        .y = dot(onPlane, stepY) / dot(stepY, stepY),
    };
}

auto CameraRays::shiftOnLens(
    const Vec2& random
) const -> Vec3
{
    const auto radius = std::sqrt(random.x);
    auto point = pointOnCircle(random.y);

    if (blades > 0)
    {
        const auto count = static_cast<float>(blades);
        const auto side = std::floor(random.y * count);
        const auto share = (random.y * count) - side;
        const auto from = pointOnCircle(side / count);
        const auto to = pointOnCircle(std::min(1.0F, (side + 1) / count));
        point = {
            .x = std::lerp(from.x, to.x, share),
            .y = std::lerp(from.y, to.y, share),
        };
    }

    return (lensX * (radius * point.x)) + (lensY * (radius * point.y));
}

} // namespace raytracer
