#ifndef RAYTRACER_SCENE_SHAPESURFACE_HPP
#define RAYTRACER_SCENE_SHAPESURFACE_HPP

#include "raytracer/Math/Vec3.hpp"

namespace raytracer
{

struct ShapeSurface
{
    Vec3 point;
    Vec3 normal;
    Vec3 tangent;
    Vec2 uv{.x = 0, .y = 0};
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SHAPESURFACE_HPP
