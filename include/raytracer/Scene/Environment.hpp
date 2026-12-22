#ifndef RAYTRACER_SCENE_ENVIRONMENT_HPP
#define RAYTRACER_SCENE_ENVIRONMENT_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <optional>

namespace raytracer
{

struct Environment
{
    Vec3 color;
    std::optional<Image<Vec3>> image;
    float rotation = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_ENVIRONMENT_HPP
