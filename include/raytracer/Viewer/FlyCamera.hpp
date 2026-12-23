#ifndef RAYTRACER_VIEWER_FLYCAMERA_HPP
#define RAYTRACER_VIEWER_FLYCAMERA_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

namespace raytracer
{

class FlyCamera
{
public:

    explicit FlyCamera(const Camera& camera);

    auto turn(float rightDegrees, float upDegrees) -> void;

    auto move(const Vec3& rightUpForward) -> void;

    // * turns around the target instead of around itself.
    auto orbit(float rightDegrees, float upDegrees) -> void;

    // * multiplies the distance to the target.
    auto approach(float factor) -> void;

    auto setTarget(const Vec3& target) -> void;

    // * for the settings that do not move the camera.
    [[nodiscard]] auto lens() -> Camera&;

    [[nodiscard]] auto camera() const -> const Camera&;

private:

    [[nodiscard]] auto forward() const -> Vec3;

    Camera camera_;
    Vec3 up_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_FLYCAMERA_HPP
