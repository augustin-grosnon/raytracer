#ifndef RAYTRACER_SCENE_LIGHT_HPP
#define RAYTRACER_SCENE_LIGHT_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>

namespace raytracer
{

enum class LightKind : std::uint32_t
{
    Facet,
    Sphere,
    Environment
};

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Light
{
    LightKind kind = LightKind::Facet;
    std::uint32_t primitive = 0;
    float probability = 0;
    float area = 0;
    Vec3 center;
    float radius = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LIGHT_HPP
