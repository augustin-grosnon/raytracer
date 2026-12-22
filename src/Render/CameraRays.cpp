#include "raytracer/Render/CameraRays.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cmath>
#include <numbers>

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
    };
}

auto CameraRays::through(
    const Vec2& pixel, const Vec2& lens
) const -> Ray
{
    const auto radius = std::sqrt(lens.x);
    const auto around = pointOnCircle(lens.y);
    const auto shift = (lensX * (radius * around.x)) + (lensY * (radius * around.y));

    return {
        .origin = origin + shift,
        .direction = normalize(corner + (stepX * pixel.x) + (stepY * pixel.y) - shift),
    };
}

} // namespace raytracer
