#ifndef RAYTRACER_SCENE_CAMERA_HPP
#define RAYTRACER_SCENE_CAMERA_HPP

#include "raytracer/Math/Vec3.hpp"

namespace raytracer
{

struct Camera
{
    Vec3 position{0, 0, 1};
    Vec3 target;
    Vec3 up{0, 1, 0};
    float fieldOfView = 40;
    float aperture = 0;

    // * straight sides of the opening, or 0 for a round one.
    int blades = 0;

    // * the view starts at this distance, to look through a wall.
    float cut = 0;

    float focusDistance = 0;

    [[nodiscard]] auto start() const -> Vec3
    {
        return position + (normalize(target - position) * cut);
    }
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_CAMERA_HPP
