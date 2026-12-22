#ifndef RAYTRACER_SCENE_MATERIAL_HPP
#define RAYTRACER_SCENE_MATERIAL_HPP

#include "raytracer/Scene/Index.hpp"

#include <cstdint>

namespace raytracer
{

enum class MaterialKind : std::uint32_t
{
    Diffuse,
    Metal,
    Glass,
    Plastic,
    Light,
    Boundary
};

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Material
{
    MaterialKind kind = MaterialKind::Diffuse;
    std::uint32_t texture = 0;
    float roughness = 0;
    float refractiveIndex = 1.5F;
    float intensity = 1;
    std::int32_t normalMap = none;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_MATERIAL_HPP
