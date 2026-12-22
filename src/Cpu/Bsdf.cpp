#include "raytracer/Cpu/Bsdf.hpp"

#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto smoothestAlpha = 1e-3F;

auto fifthPower(
    float value
) -> float
{
    const auto square = value * value;
    return square * square * value;
}

auto schlick(
    float normalReflectance, float cosine
) -> float
{
    return normalReflectance +
           ((1 - normalReflectance) * fifthPower(std::clamp(1 - cosine, 0.0F, 1.0F)));
}

auto schlick(
    const Vec3& normalReflectance, float cosine
) -> Vec3
{
    return normalReflectance +
           ((Vec3{1} - normalReflectance) * fifthPower(std::clamp(1 - cosine, 0.0F, 1.0F)));
}

auto normalReflectance(
    float refractiveRatio
) -> float
{
    const auto ratio = (1 - refractiveRatio) / (1 + refractiveRatio);
    return ratio * ratio;
}

auto dielectricReflectance(
    float cosineIn, float ratio
) -> float
{
    const auto sineSquared = ratio * ratio * (1 - (cosineIn * cosineIn));

    if (sineSquared >= 1)
    {
        return 1;
    }

    const auto cosineOut = std::sqrt(1 - sineSquared);
    const auto parallel = (cosineIn - (ratio * cosineOut)) / (cosineIn + (ratio * cosineOut));
    const auto perpendicular = ((ratio * cosineIn) - cosineOut) / ((ratio * cosineIn) + cosineOut);

    return ((parallel * parallel) + (perpendicular * perpendicular)) / 2;
}

struct Microfacets
{
    float alphaSquared;

    [[nodiscard]] auto distribution(
        float cosine
    ) const -> float
    {
        const auto base = (cosine * cosine * (alphaSquared - 1)) + 1;
        return alphaSquared / (pi * base * base);
    }

    [[nodiscard]] auto lambda(
        float cosine
    ) const -> float
    {
        const auto cosineSquared = cosine * cosine;
        const auto tangentSquared = (1 - cosineSquared) / cosineSquared;
        return (std::sqrt(1 + (alphaSquared * tangentSquared)) - 1) / 2;
    }

    [[nodiscard]] auto masking(
        float cosine
    ) const -> float
    {
        return 1 / (1 + lambda(cosine));
    }

    [[nodiscard]] auto masking(
        float cosineOut, float cosineIn
    ) const -> float
    {
        return 1 / (1 + lambda(cosineOut) + lambda(cosineIn));
    }
};

// * visible normals through a spherical cap, from Dupuy and Benyoub 2023.
auto sampleVisibleNormal(
    const Vec3& out, float alpha, const Vec2& random
) -> Vec3
{
    const auto stretched = normalize({out.x * alpha, out.y * alpha, out.z});
    const auto angle = 2 * pi * random.x;
    const auto z = ((1 - random.y) * (1 + stretched.z)) - stretched.z;
    const auto sine = std::sqrt(std::clamp(1 - (z * z), 0.0F, 1.0F));
    const auto half = Vec3{sine * std::cos(angle), sine * std::sin(angle), z} + stretched;

    return normalize({half.x * alpha, half.y * alpha, std::max(half.z, 1e-6F)});
}

auto sampleCosine(
    const Vec2& random
) -> Vec3
{
    const auto radius = std::sqrt(random.x);
    const auto angle = 2 * pi * random.y;

    return {
        radius * std::cos(angle),
        radius * std::sin(angle),
        std::sqrt(std::max(0.0F, 1 - random.x))};
}

struct Specular
{
    float value;
    float density;
    float cosine;
};

auto evaluateSpecular(
    const Vec3& out, const Vec3& in, float alpha
) -> Specular
{
    const Microfacets facets{alpha * alpha};
    const auto half = normalize(out + in);
    const auto distribution = facets.distribution(half.z) / (4 * out.z);

    return {
        .value = distribution * facets.masking(out.z, in.z),
        .density = distribution * facets.masking(out.z),
        .cosine = dot(out, half),
    };
}

auto coatShare(
    float coat, const Vec3& color
) -> float
{
    return coat / (coat + ((1 - coat) * std::max(luminance(color), 0.05F)));
}

} // namespace

auto Bsdf::from(
    const Material& material, const Vec3& color, bool isFront
) -> Bsdf
{
    return {
        .kind = material.kind,
        .color = color,
        .alpha = material.roughness * material.roughness,
        .refractiveRatio = isFront || material.kind != MaterialKind::Glass
                               ? 1 / material.refractiveIndex
                               : material.refractiveIndex,
    };
}

auto Bsdf::isExact() const -> bool
{
    return kind == MaterialKind::Glass || (kind == MaterialKind::Metal && alpha < smoothestAlpha);
}

auto Bsdf::evaluate(
    const Vec3& out, const Vec3& in
) const -> Value
{
    if (isExact() || in.z <= 0 || out.z <= 0)
    {
        return {};
    }

    if (kind == MaterialKind::Diffuse)
    {
        return {.reflected = color * (in.z / pi), .density = in.z / pi};
    }

    const auto specular = evaluateSpecular(out, in, std::max(alpha, smoothestAlpha));

    if (kind == MaterialKind::Metal)
    {
        return {
            .reflected = schlick(color, specular.cosine) * specular.value,
            .density = specular.density,
        };
    }

    const auto normal = normalReflectance(refractiveRatio);
    const auto average = normal + ((1 - normal) / 21);
    const auto coat = schlick(normal, out.z);
    const auto base = (1 - coat) * (1 - schlick(normal, in.z)) / (1 - average);
    const auto share = coatShare(coat, color);

    return {
        .reflected =
            Vec3{schlick(normal, specular.cosine) * specular.value} + (color * (base * in.z / pi)),
        .density = (share * specular.density) + ((1 - share) * in.z / pi),
    };
}

auto Bsdf::sample(
    const Vec3& out, Sampler& sampler
) const -> std::optional<Sample>
{
    if (out.z <= 0)
    {
        return std::nullopt;
    }

    if (kind == MaterialKind::Glass)
    {
        const auto reflectance = dielectricReflectance(out.z, refractiveRatio);

        if (sampler.next1D() < reflectance)
        {
            return Sample{.direction = {-out.x, -out.y, out.z}, .weight = Vec3{1}, .isExact = true};
        }

        const auto sineSquared = refractiveRatio * refractiveRatio * (1 - (out.z * out.z));

        return Sample{
            .direction =
                {-out.x * refractiveRatio,
                 -out.y * refractiveRatio,
                 -std::sqrt(std::max(0.0F, 1 - sineSquared))},
            .weight = color,
            .isExact = true,
        };
    }

    if (isExact())
    {
        return Sample{
            .direction = {-out.x, -out.y, out.z}, .weight = schlick(color, out.z), .isExact = true};
    }

    const auto isSpecular =
        kind == MaterialKind::Metal ||
        (kind == MaterialKind::Plastic &&
         sampler.next1D() < coatShare(schlick(normalReflectance(refractiveRatio), out.z), color));

    const auto random = sampler.next2D();
    const auto direction =
        isSpecular
            ? -reflect(out, sampleVisibleNormal(out, std::max(alpha, smoothestAlpha), random))
            : sampleCosine(random);
    const auto value = evaluate(out, direction);

    if (value.density <= 0)
    {
        return std::nullopt;
    }

    return Sample{
        .direction = direction,
        .weight = value.reflected / value.density,
        .density = value.density,
    };
}

} // namespace raytracer
