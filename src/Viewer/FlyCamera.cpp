#include "raytracer/Viewer/FlyCamera.hpp"

#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer
{

namespace
{

constexpr auto closestToVertical = 1.0F;

auto toRadians(
    float degrees
) -> float
{
    return degrees * std::numbers::pi_v<float> / 180;
}

auto rotate(
    const Vec3& value, const Vec3& axis, float angle
) -> Vec3
{
    const auto cosine = std::cos(angle);

    return (value * cosine) + (cross(axis, value) * std::sin(angle)) +
           (axis * (dot(axis, value) * (1 - cosine)));
}

auto rightOf(
    const Vec3& forward, const Vec3& up
) -> Vec3
{
    const auto side = cross(forward, up);

    return dot(side, side) < 1e-12F ? Basis::around(forward).tangent : normalize(side);
}

} // namespace

FlyCamera::FlyCamera(
    const Camera& camera
)
    : camera_(camera)
    , up_(normalize(camera.up))
{
}

auto FlyCamera::turn(
    float rightDegrees, float upDegrees
) -> void
{
    const auto distance = length(camera_.target - camera_.position);
    const auto direction = forward();
    const auto fromUp =
        std::acos(std::clamp(dot(direction, up_), -1.0F, 1.0F)) * 180 / std::numbers::pi_v<float>;
    const auto climb =
        fromUp - std::clamp(fromUp - upDegrees, closestToVertical, 180 - closestToVertical);
    const auto pitched = rotate(direction, rightOf(direction, up_), toRadians(climb));
    const auto turned = normalize(rotate(pitched, up_, toRadians(-rightDegrees)));

    camera_.target = camera_.position + (turned * distance);
}

auto FlyCamera::move(
    const Vec3& rightUpForward
) -> void
{
    const auto direction = forward();
    const auto step = (rightOf(direction, up_) * rightUpForward.x) + (up_ * rightUpForward.y) +
                      (direction * rightUpForward.z);

    camera_.position += step;
    camera_.target += step;
}

auto FlyCamera::orbit(
    float rightDegrees, float upDegrees
) -> void
{
    const auto center = camera_.target;
    turn(rightDegrees, upDegrees);
    camera_.position += center - camera_.target;
    camera_.target = center;
}

auto FlyCamera::approach(
    float factor
) -> void
{
    camera_.position = camera_.target + ((camera_.position - camera_.target) * factor);
}

auto FlyCamera::setTarget(
    const Vec3& target
) -> void
{
    camera_.target = target;
}

auto FlyCamera::lens() -> Camera&
{
    return camera_;
}

auto FlyCamera::camera() const -> const Camera&
{
    return camera_;
}

auto FlyCamera::forward() const -> Vec3
{
    return normalize(camera_.target - camera_.position);
}

} // namespace raytracer
