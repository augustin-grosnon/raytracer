#include "raytracer/Scene/Material.hpp"

#include "raytracer/Math/Fresnel.hpp"
#include "raytracer/Math/Microfacets.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace raytracer
{

namespace
{

// * the light that leaves the surface after a tiny mirror sent it there.
auto keptBy(
    const Microfacets& facets, const Vec3& out, const Vec3& normal, float refractiveRatio
) -> float
{
    const auto cosine = dot(out, normal);
    const auto kept = [&](float in) -> float {
        return facets.masking(out.z, in) / facets.masking(out.z);
    };
    const auto reflected = (2 * cosine * normal.z) - out.z;

    if (refractiveRatio == 0)
    {
        return reflected > 0 ? kept(reflected) : 0;
    }

    const auto reflectance = dielectricReflectance(cosine, refractiveRatio);
    auto total = reflected > 0 ? reflectance * kept(reflected) : 0;

    if (reflectance < 1)
    {
        const auto sineSquared = refractiveRatio * refractiveRatio * (1 - (cosine * cosine));
        const auto passed =
            (normal.z * ((refractiveRatio * cosine) - std::sqrt(std::max(0.0F, 1 - sineSquared)))) -
            (out.z * refractiveRatio);
        total += passed < 0 ? (1 - reflectance) * kept(passed) : 0;
    }

    return total;
}

auto sharesOf(
    float roughness, float refractiveRatio
) -> KeptShares::Side
{
    constexpr auto steps = 64;
    const Microfacets facets{std::max(roughness * roughness, smoothestAlpha)};
    KeptShares::Side shares{};

    for (auto index = std::size_t{0}; index < shares.size(); ++index)
    {
        const auto cosine =
            std::max(static_cast<float>(index) / static_cast<float>(shares.size() - 1), 1e-2F);
        const Vec3 out{std::sqrt(1 - (cosine * cosine)), 0, cosine};
        auto total = 0.0F;

        for (auto row = 0; row < steps; ++row)
        {
            for (auto column = 0; column < steps; ++column)
            {
                const auto normal = facets.sampleVisibleNormal(
                    out,
                    {.x = (static_cast<float>(column) + 0.5F) / steps,
                     .y = (static_cast<float>(row) + 0.5F) / steps}
                );
                total += keptBy(facets, out, normal, refractiveRatio);
            }
        }

        shares[index] = total / (steps * steps);
    }

    return shares;
}

} // namespace

auto KeptShares::of(
    const Material& material
) -> KeptShares
{
    KeptShares result;

    if (isSmooth(material))
    {
        return result;
    }

    if (material.kind == MaterialKind::Metal)
    {
        result.outside = sharesOf(material.roughness, 0);
    }
    else if (material.kind == MaterialKind::Glass)
    {
        result.outside = sharesOf(material.roughness, 1 / material.refractiveIndex);
        result.inside = sharesOf(material.roughness, material.refractiveIndex);
    }

    return result;
}

} // namespace raytracer
