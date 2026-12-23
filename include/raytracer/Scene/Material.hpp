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

// * a rougher metal than this has highlights that a light sample can hit.
inline constexpr auto smoothestAlpha = 1e-3F;

[[nodiscard]] constexpr auto isSmooth(
    const Material& material
) -> bool
{
    return material.kind == MaterialKind::Glass ||
           (material.kind == MaterialKind::Metal &&
            material.roughness * material.roughness < smoothestAlpha);
}

} // namespace raytracer

#endif // RAYTRACER_SCENE_MATERIAL_HPP
