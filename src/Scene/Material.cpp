#include "raytracer/Scene/Material.hpp"

#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Fresnel.hpp"
#include "raytracer/Math/Microfacets.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <tuple>

namespace raytracer
{

namespace
{

auto keptBy(
    const Microfacets& facets, const Vec3& out, const Vec3& normal, float refractiveRatio
) -> float
{
    const auto cosine = dot(out, normal);
    const auto kept = [&](const Vec3& in) -> float {
        return facets.masking(out, in) / facets.masking(out);
    };
    const auto reflected = (normal * (2 * cosine)) - out;

    if (refractiveRatio == 0)
    {
        return reflected.z > 0 ? kept(reflected) : 0;
    }

    const auto reflectance = dielectricReflectance(cosine, refractiveRatio);
    auto total = reflected.z > 0 ? reflectance * kept(reflected) : 0;

    if (reflectance < 1)
    {
        const auto sineSquared = refractiveRatio * refractiveRatio * (1 - (cosine * cosine));
        const auto passed =
            (normal * ((refractiveRatio * cosine) - std::sqrt(std::max(0.0F, 1 - sineSquared)))) -
            (out * refractiveRatio);
        total += passed.z < 0 ? (1 - reflectance) * kept(passed) : 0;
    }

    return total;
}

auto cosineAt(
    std::size_t index
) -> float
{
    constexpr auto last = std::tuple_size_v<KeptShares::Side> - 1;
    return std::max(static_cast<float>(index) / static_cast<float>(last), 1e-2F);
}

auto sharesOf(
    const Microfacets& facets, float refractiveRatio
) -> KeptShares::Side
{
    constexpr auto steps = 64;
    KeptShares::Side shares{};

    for (auto index = std::size_t{0}; index < shares.size(); ++index)
    {
        const auto cosine = cosineAt(index);
        const auto sine = std::sqrt(1 - (cosine * cosine));
        auto total = 0.0F;

        for (auto row = 0; row < steps; ++row)
        {
            for (auto column = 0; column < steps; ++column)
            {
                const auto around =
                    pointOnCircle((static_cast<float>((row * steps) + column) * 0.618034F) + 0.5F);
                const Vec3 out{sine * around.x, sine * around.y, cosine};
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

auto velvetShares(
    float roughness
) -> KeptShares
{
    constexpr auto steps = 64;
    constexpr auto pi = std::numbers::pi_v<float>;
    KeptShares result;

    for (auto index = std::size_t{0}; index < result.outside.size(); ++index)
    {
        const auto cosine = cosineAt(index);
        const Vec3 out{std::sqrt(1 - (cosine * cosine)), 0, cosine};
        auto total = 0.0F;

        for (auto row = 0; row < steps; ++row)
        {
            const auto z = (static_cast<float>(row) + 0.5F) / steps;
            const auto radius = std::sqrt(1 - (z * z));

            for (auto column = 0; column < steps; ++column)
            {
                const auto around = pointOnCircle((static_cast<float>(column) + 0.5F) / steps);
                total += fuzzOf(roughness, out, {radius * around.x, radius * around.y, z});
            }
        }

        result.outside[index] = total * 2 * pi / (steps * steps);
    }

    const auto strength = std::min(1.0F, 0.95F / std::ranges::max(result.outside));
    auto average = 0.0F;

    for (auto index = std::size_t{0}; index < result.outside.size(); ++index)
    {
        result.outside[index] *= strength;
    }

    for (auto step = 0; step < steps; ++step)
    {
        const auto cosine = (static_cast<float>(step) + 0.5F) / steps;
        average += 2 * cosine * shareAt(result.outside, cosine) / steps;
    }

    result.inside[0] = average;
    result.inside[1] = strength;
    return result;
}

} // namespace

// * from Estevez and Kulla 2017, with the masking of Ashikhmin.
auto fuzzOf(
    float roughness, const Vec3& out, const Vec3& in
) -> float
{
    const auto half = normalize(out + in);
    const auto power = 1 / std::clamp(roughness, 0.1F, 1.0F);
    const auto sine = std::sqrt(std::max(0.0F, 1 - (half.z * half.z)));
    const auto distribution = (2 + power) * std::pow(sine, power) / (2 * std::numbers::pi_v<float>);
    return distribution * in.z / (4 * (out.z + in.z - (out.z * in.z)));
}

auto shareAt(
    const KeptShares::Side& shares, float cosine
) -> float
{
    const auto position = std::clamp(cosine, 0.0F, 1.0F) * static_cast<float>(shares.size() - 1);
    const auto index = std::min(static_cast<std::size_t>(position), shares.size() - 2);
    const auto part = position - static_cast<float>(index);
    return shares[index] + ((shares[index + 1] - shares[index]) * part);
}

auto KeptShares::of(
    const Material& material
) -> KeptShares
{
    if (material.kind == MaterialKind::Velvet)
    {
        return velvetShares(material.roughness);
    }

    KeptShares result;

    if (isSmooth(material))
    {
        return result;
    }

    if (material.kind == MaterialKind::Metal)
    {
        result.outside = sharesOf(Microfacets::of(material.roughness, material.brushed), 0);
    }
    else if (material.kind == MaterialKind::Glass)
    {
        const auto facets = Microfacets::of(material.roughness, 0);
        result.outside = sharesOf(facets, 1 / material.refractiveIndex);
        result.inside = sharesOf(facets, material.refractiveIndex);
    }

    return result;
}

} // namespace raytracer
