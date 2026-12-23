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
    float dispersion = 0;
    float filmThickness = 0;
    float filmIndex = 1.33F;
    std::uint32_t isThin = 0;
    KeptShares keptShares;
};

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

inline constexpr auto roughestFocus = 0.35F;

[[nodiscard]] constexpr auto isFocusing(
    const Material& material
) -> bool
{
    return isSmooth(material) ||
           ((material.kind == MaterialKind::Metal || material.kind == MaterialKind::Glass) &&
            material.roughness <= roughestFocus);
}

} // namespace raytracer

#endif // RAYTRACER_SCENE_MATERIAL_HPP
