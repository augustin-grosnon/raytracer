#ifndef RAYTRACER_SCENE_MEDIUM_HPP
#define RAYTRACER_SCENE_MEDIUM_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>

namespace raytracer
{

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Medium
{
    float density = 0;
    Vec3 absorption;
    float forward = 0;
    std::uint32_t texture = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_MEDIUM_HPP
