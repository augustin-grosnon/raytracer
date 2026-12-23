#ifndef RAYTRACER_SCENE_MEDIUM_HPP
#define RAYTRACER_SCENE_MEDIUM_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>

namespace raytracer
{

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Medium
{
    // * how much of the light it scatters, and of each color it removes, per unit of length.
    float density = 0;
    Vec3 absorption;

    // * from -1, back to where light comes from, to 1, straight on.
    float forward = 0;
    std::uint32_t texture = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_MEDIUM_HPP
