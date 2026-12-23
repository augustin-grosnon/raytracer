#include "raytracer/Cpu/Bsdf.hpp"

#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Fresnel.hpp"
#include "raytracer/Math/Microfacets.hpp"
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

auto average(
    const Vec3& value
) -> float
{
    return (value.x + value.y + value.z) / 3;
}

auto sampleCosine(
    const Vec2& random
) -> Vec3
{
    const auto radius = std::sqrt(random.x);
    const auto around = pointOnCircle(random.y);

    return {radius * around.x, radius * around.y, std::sqrt(std::max(0.0F, 1 - random.x))};
}

struct Specular
{
    float value;
    float density;
    float cosine;
};

auto evaluateSpecular(
    const Vec3& out, const Vec3& in, const Microfacets& facets
) -> Specular
{
    const auto half = normalize(out + in);
    const auto distribution = facets.distribution(half) / (4 * out.z);

    return {
        .value = distribution * facets.masking(out, in),
        .density = distribution * facets.masking(out),
        .cosine = dot(out, half),
    };
}

auto coatShare(
    float coat, const Vec3& color
) -> float
{
    return coat / (coat + ((1 - coat) * std::max(luminance(color), 0.05F)));
}

auto indexAt(
    const Material& material, float wavelength
) -> float
{
    // * Cauchy's law.
    const auto micrometers = 0.4F + (0.3F * wavelength);
    return material.refractiveIndex +
           (material.dispersion * ((1 / (micrometers * micrometers)) - 2.896F) / 3.268F);
}

// * from Portsmouth, Kutz and Hill 2025.
auto roughDiffuseShare(
    float cosine, float roughness
) -> float
{
    const auto rest = 1 - cosine;
    const auto shape =
        rest * (0.0571085289F +
                (rest * (0.491881867F + (rest * (-0.332181442F + (rest * 0.0714429953F))))));
    return (1 + (roughness * shape)) / (1 + ((0.5F - (2 / (3 * pi))) * roughness));
}

} // namespace

auto colorOf(
    float wavelength
) -> Vec3
{
    const auto bump = [&](float center, float width) -> float {
        const auto distance = std::abs(wavelength - center) / width;

        if (distance >= 1)
        {
            return 0;
        }

        const auto wave = std::cos(distance * pi / 2);
        return wave * wave / width;
    };

    return {bump(0.75F, 0.25F), bump(0.47F, 0.23F), bump(0.2F, 0.2F)};
}

auto Bsdf::from(
    const Material& material, const Vec3& color, bool isFront, std::optional<float> wavelength
) -> Bsdf
{
    const auto index = wavelength ? indexAt(material, *wavelength) : material.refractiveIndex;
    const auto isExact = isSmooth(material);
    const auto isInside = !isFront && material.kind == MaterialKind::Glass && material.isThin == 0;

    return {
        .material = &material,
        .color = color,
        .isInside = isInside,
        .isExact = isExact,
        .isFocusing = isExact || raytracer::isFocusing(material),
        .facets = Microfacets::of(
            material.roughness, material.kind == MaterialKind::Metal ? material.brushed : 0
        ),
        .viewerIndex = isInside ? index : 1,
        .refractiveRatio = isInside ? index : 1 / index,
    };
}

auto Bsdf::kind() const -> MaterialKind
{
    return material->kind;
}

auto Bsdf::keptShare(
    float cosine
) const -> float
{
    const auto& shares = material->keptShares;
    return shareAt(isInside ? shares.inside : shares.outside, cosine);
}

auto Bsdf::turned() const -> Bsdf
{
    auto result = *this;
    result.isInside = !isInside;
    result.viewerIndex = viewerIndex / refractiveRatio;
    result.refractiveRatio = 1 / refractiveRatio;
    return result;
}

auto Bsdf::crossingGain() const -> float
{
    return material->isThin != 0 || kind() == MaterialKind::Paper
               ? 1
               : refractiveRatio * refractiveRatio;
}

// * from Belcour and Barla 2017.
auto Bsdf::filmReflectance(
    float cosine
) const -> Vec3
{
    const auto isMetal = kind() == MaterialKind::Metal;
    const auto index = material->filmIndex;
    const auto toFilm = viewerIndex / index;
    const auto top = dielectricReflectance(cosine, toFilm);

    if (top >= 1)
    {
        return Vec3{1};
    }

    const auto inside = std::sqrt(1 - (toFilm * toFilm * (1 - (cosine * cosine))));
    const auto baseIndex = viewerIndex / refractiveRatio;
    const auto base =
        isMetal ? schlick(color, inside) : Vec3{dielectricReflectance(inside, index / baseIndex)};
    const auto isFlippedOnTop = viewerIndex < index;
    const auto isFlippedBelow = !isMetal && baseIndex < index;
    const auto shift = isFlippedOnTop == isFlippedBelow ? 0.0F : pi;
    const auto path = 2 * index * material->filmThickness * inside;

    const auto channel = [&](float bottom, float wavelength, float width) -> float {
        const auto both = top * bottom;
        const auto through = (1 - top) * (1 - top);
        const auto mean = through * bottom / (1 - std::min(both, 0.9999F));
        const auto phase = 2 * pi * path / wavelength;
        const auto blur = phase * width / wavelength;
        auto result = top + mean;
        auto strength = mean - (1 - top);

        for (auto order = 1; order <= 2; ++order)
        {
            const auto turns = static_cast<float>(order);
            strength *= std::sqrt(both);
            result += 2 * strength * std::exp(-turns * turns * blur * blur / 2) *
                      std::cos(turns * (phase + shift));
        }

        return std::clamp(result, 0.0F, 1.0F);
    };

    return {
        channel(base.x, 610, 30),
        channel(base.y, 545, 30),
        channel(base.z, 455, 22),
    };
}

auto Bsdf::reflectance(
    float cosine
) const -> Vec3
{
    if (material->filmThickness > 0)
    {
        return filmReflectance(cosine);
    }

    if (kind() == MaterialKind::Metal)
    {
        return schlick(color, cosine);
    }

    const auto once = dielectricReflectance(cosine, refractiveRatio);
    return Vec3{material->isThin != 0 ? 2 * once / (1 + once) : once};
}

auto Bsdf::evaluateDiffuse(
    const Vec3& out, const Vec3& in
) const -> Value
{
    const auto density = in.z / pi;
    const auto roughness = material->roughness;

    if (roughness <= 0)
    {
        return {.reflected = color * density, .density = density};
    }

    const auto along = (in.x * out.x) + (in.y * out.y);
    const auto ridge = along > 0 ? along / std::max(in.z, out.z) : along;
    const auto once = (1 + (roughness * ridge)) / (1 + ((0.5F - (2 / (3 * pi))) * roughness));
    const auto shareOut = roughDiffuseShare(out.z, roughness);
    const auto shareIn = roughDiffuseShare(in.z, roughness);
    const auto mean = (1 + (((2.0F / 3) - (28 / (15 * pi))) * roughness)) /
                      (1 + ((0.5F - (2 / (3 * pi))) * roughness));
    const auto again =
        std::max(1 - shareOut, 1e-7F) * std::max(1 - shareIn, 1e-7F) / std::max(1 - mean, 1e-7F);
    const auto bounced = color * color * mean / (Vec3{1} - (color * (1 - mean)));

    return {.reflected = ((color * once) + (bounced * again)) * density, .density = density};
}

auto Bsdf::evaluateVelvet(
    const Vec3& out, const Vec3& in
) const -> Value
{
    const auto& [shares, rest] = material->keptShares;
    const auto density = in.z / pi;
    const auto fuzz = fuzzOf(material->roughness, out, in) * rest[1];
    const auto base =
        (1 - shareAt(shares, out.z)) * (1 - shareAt(shares, in.z)) / (1 - rest[0]) * density;
    const Vec3 tint{std::sqrt(color.x), std::sqrt(color.y), std::sqrt(color.z)};
    return {.reflected = (tint * fuzz) + (color * base), .density = density};
}

// * from Walter 2007, without the change of brightness between two indices.
auto Bsdf::evaluateRefraction(
    const Vec3& out, const Vec3& in
) const -> Value
{
    const auto sum = (out * refractiveRatio) + in;
    const auto half = normalize(sum.z < 0 ? -sum : sum);
    const auto cosineOut = dot(out, half);
    const auto cosineIn = dot(in, half);

    if (cosineOut <= 0 || cosineIn >= 0)
    {
        return {};
    }

    const auto bend = (refractiveRatio * cosineOut) + cosineIn;
    const auto facing = facets.distribution(half) * cosineOut * -cosineIn / (out.z * bend * bend);
    const auto reflected = reflectance(cosineOut);

    return {
        .reflected =
            color * (Vec3{1} - reflected) * (facing * facets.masking(out, in) / keptShare(out.z)),
        .density = (1 - average(reflected)) * facing * facets.masking(out),
    };
}

auto Bsdf::evaluate(
    const Vec3& out, const Vec3& in
) const -> Value
{
    if (isExact || out.z <= 0)
    {
        return {};
    }

    if (kind() == MaterialKind::Paper)
    {
        const auto share = in.z > 0 ? 1 - material->through : material->through;
        const auto density = share * std::abs(in.z) / pi;
        return {.reflected = color * density, .density = density};
    }

    if (in.z <= 0)
    {
        return kind() == MaterialKind::Glass && in.z < 0 ? evaluateRefraction(out, in) : Value{};
    }

    if (kind() == MaterialKind::Diffuse)
    {
        return evaluateDiffuse(out, in);
    }

    if (kind() == MaterialKind::Velvet)
    {
        return evaluateVelvet(out, in);
    }

    if (kind() == MaterialKind::Plastic)
    {
        const auto parts = plasticParts(out, in);
        return {.reflected = Vec3{parts.coat} + (color * parts.base), .density = parts.density};
    }

    const auto specular = evaluateSpecular(out, in, facets);

    if (kind() == MaterialKind::Glass)
    {
        const auto reflected = reflectance(specular.cosine);
        return {
            .reflected = reflected * (specular.value / keptShare(out.z)),
            .density = average(reflected) * specular.density,
        };
    }

    // * from Turquin 2019.
    const auto share = keptShare(out.z);
    const auto gain = Vec3{1} + (color * ((1 - share) / share));

    return {
        .reflected = reflectance(specular.cosine) * gain * specular.value,
        .density = specular.density,
    };
}

auto Bsdf::plasticParts(
    const Vec3& out, const Vec3& in
) const -> PlasticParts
{
    const auto specular = evaluateSpecular(out, in, facets);
    const auto normal = normalReflectance(refractiveRatio);
    const auto mean = normal + ((1 - normal) / 21);
    const auto coat = schlick(normal, out.z);
    const auto base = (1 - coat) * (1 - schlick(normal, in.z)) / (1 - mean);
    const auto share = coatShare(coat, color);

    return {
        .coat = schlick(normal, specular.cosine) * specular.value,
        .base = base * in.z / pi,
        .density = (share * specular.density) + ((1 - share) * in.z / pi),
    };
}

auto Bsdf::coatShareOf(
    const Vec3& out, const Vec3& in
) const -> Vec3
{
    if (kind() != MaterialKind::Plastic || out.z <= 0 || in.z <= 0)
    {
        return {};
    }

    const auto parts = plasticParts(out, in);
    const auto coat = std::max(parts.coat, 1e-20F);
    return Vec3{coat} / (Vec3{coat} + (color * parts.base));
}

auto Bsdf::sharpCoatShareOf(
    const Vec3& out, const Vec3& in
) const -> float
{
    if (kind() != MaterialKind::Plastic || material->roughness > roughestFocus || out.z <= 0 ||
        in.z <= 0)
    {
        return 0;
    }

    const auto parts = plasticParts(out, in);
    const auto whole = parts.coat + (parts.base * luminance(color));
    return whole > 0 ? parts.coat / whole : 0;
}

auto Bsdf::hasBase() const -> bool
{
    return kind() == MaterialKind::Diffuse || kind() == MaterialKind::Plastic;
}

auto Bsdf::enteringBase(
    const Vec3& in
) const -> float
{
    return kind() == MaterialKind::Plastic ? 1 - schlick(normalReflectance(refractiveRatio), in.z)
                                           : 1;
}

auto Bsdf::leavingBase(
    const Vec3& out
) const -> Vec3
{
    if (kind() != MaterialKind::Plastic)
    {
        return color / pi;
    }

    const auto normal = normalReflectance(refractiveRatio);
    const auto mean = normal + ((1 - normal) / 21);
    return color * ((1 - schlick(normal, out.z)) / (pi * (1 - mean)));
}

auto Bsdf::sampleSmoothGlass(
    const Vec3& out, float random
) const -> Sample
{
    const auto reflected = reflectance(out.z);
    const auto chance = average(reflected);

    if (random < chance)
    {
        return {
            .direction = {-out.x, -out.y, out.z}, .weight = reflected / chance, .isExact = true};
    }

    const auto weight = color * (Vec3{1} - reflected) / (1 - chance);

    if (material->isThin != 0)
    {
        return {.direction = -out, .weight = weight, .isExact = true};
    }

    const auto sineSquared = refractiveRatio * refractiveRatio * (1 - (out.z * out.z));

    return {
        .direction =
            {-out.x * refractiveRatio,
             -out.y * refractiveRatio,
             -std::sqrt(std::max(0.0F, 1 - sineSquared))},
        .weight = weight,
        .isExact = true,
    };
}

auto Bsdf::sampleRoughGlass(
    const Vec3& out, Sampler& sampler
) const -> Vec3
{
    const auto normal = facets.sampleVisibleNormal(out, sampler.next2D());
    const auto cosine = dot(out, normal);

    if (sampler.next1D() < average(reflectance(cosine)))
    {
        const auto direction = -reflect(out, normal);
        return direction.z > 0 ? direction : Vec3{};
    }

    const auto sineSquared = refractiveRatio * refractiveRatio * (1 - (cosine * cosine));
    const auto direction =
        (normal * ((refractiveRatio * cosine) - std::sqrt(std::max(0.0F, 1 - sineSquared)))) -
        (out * refractiveRatio);
    return direction.z < 0 ? direction : Vec3{};
}

auto Bsdf::sample(
    const Vec3& out, Sampler& sampler
) const -> std::optional<Sample>
{
    if (out.z <= 0)
    {
        return std::nullopt;
    }

    if (isExact)
    {
        return kind() == MaterialKind::Glass ? sampleSmoothGlass(out, sampler.next1D())
                                             : Sample{
                                                   .direction = {-out.x, -out.y, out.z},
                                                   .weight = reflectance(out.z),
                                                   .isExact = true,
                                               };
    }

    Vec3 direction;

    if (kind() == MaterialKind::Glass)
    {
        direction = sampleRoughGlass(out, sampler);
    }
    else if (kind() == MaterialKind::Paper)
    {
        direction = sampleCosine(sampler.next2D());
        direction.z = sampler.next1D() < material->through ? -direction.z : direction.z;
    }
    else
    {
        const auto isSpecular =
            kind() == MaterialKind::Metal ||
            (kind() == MaterialKind::Plastic &&
             sampler.next1D() <
                 coatShare(schlick(normalReflectance(refractiveRatio), out.z), color));
        const auto random = sampler.next2D();
        direction = isSpecular ? -reflect(out, facets.sampleVisibleNormal(out, random))
                               : sampleCosine(random);
    }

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
