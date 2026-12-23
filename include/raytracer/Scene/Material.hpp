#ifndef RAYTRACER_SCENE_MATERIAL_HPP
#define RAYTRACER_SCENE_MATERIAL_HPP

#include "raytracer/Scene/Index.hpp"

#include <array>
#include <cstddef>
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

// * light that leaves rough metal or glass at once, for cosines from 0 to 1. The rest bounces
// * between its tiny mirrors first.
struct KeptShares
{
    using Side = std::array<float, 8>;

    Side outside = {1, 1, 1, 1, 1, 1, 1, 1};
    Side inside = {1, 1, 1, 1, 1, 1, 1, 1};

    [[nodiscard]] static auto of(const struct Material& material) -> KeptShares;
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

    // * how much more glass bends blue than red.
    float dispersion = 0;

    // * in nanometers, 0 without a film.
    float filmThickness = 0;
    float filmIndex = 1.33F;

    // * 1 for a pane or a bubble, that light crosses without bending.
    std::uint32_t isThin = 0;
    KeptShares keptShares;
};

// * a rougher metal than this has highlights that a light sample can hit.
inline constexpr auto smoothestAlpha = 1e-3F;

[[nodiscard]] constexpr auto isSmooth(
    const Material& material
) -> bool
{
    const auto isPolished = material.roughness * material.roughness < smoothestAlpha;
    const auto bendsLight = material.refractiveIndex < 0.999F || material.refractiveIndex > 1.001F;

    return (material.kind == MaterialKind::Metal && isPolished) ||
           (material.kind == MaterialKind::Glass &&
            (isPolished || material.isThin != 0 || !bendsLight));
}

// * smooth enough to gather light into bright spots, which lamp paths find better than camera
// paths.
[[nodiscard]] constexpr auto isFocusing(
    const Material& material
) -> bool
{
    constexpr auto roughest = 0.35F;
    return isSmooth(material) ||
           ((material.kind == MaterialKind::Metal || material.kind == MaterialKind::Glass) &&
            material.roughness <= roughest);
}

} // namespace raytracer

#endif // RAYTRACER_SCENE_MATERIAL_HPP
