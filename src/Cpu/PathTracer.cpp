#include "raytracer/Cpu/PathTracer.hpp"

#include "raytracer/Cpu/Bsdf.hpp"
#include "raytracer/Cpu/LightSampling.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>

namespace raytracer
{

namespace
{

auto checkOf(
    const Vec3& from, const LightSample& light, const Vec3& seen
) -> LampCheck
{
    return {
        .target = from + (light.direction * std::min(light.distance, 1e4F)),
        .isMade = true,
        .isReached = largest(seen) > 0,
    };
}

} // namespace

auto PathTracer::scatter(
    const Vec3& direction, float forward, const Vec2& random
) -> Vec3
{
    const auto z = 1 - (2 * random.x);
    const auto around = pointOnCircle(random.y);

    if (forward == 0)
    {
        const auto radius = std::sqrt(std::max(0.0F, 1 - (z * z)));
        return {radius * around.x, radius * around.y, z};
    }

    auto cosine = z;

    if (std::abs(forward) > 1e-3F)
    {
        const auto square = forward * forward;
        const auto part = (1 - square) / (1 + (forward * z));
        cosine = std::clamp((1 + square - (part * part)) / (2 * forward), -1.0F, 1.0F);
    }

    const auto sine = std::sqrt(std::max(0.0F, 1 - (cosine * cosine)));
    return Basis::around(direction).toWorld({sine * around.x, sine * around.y, cosine});
}

auto PathTracer::scatterDensity(
    float cosine, float forward
) -> float
{
    if (forward == 0)
    {
        return 1 / (4 * std::numbers::pi_v<float>);
    }

    const auto square = forward * forward;
    const auto base = std::max(1 + square - (2 * forward * cosine), 1e-6F);
    return (1 - square) / (4 * std::numbers::pi_v<float> * base * std::sqrt(base));
}

auto PathTracer::splitColors(
    const Material& material, Vec3& color, std::optional<float> wavelength, Sampler& sampler
) -> std::optional<float>
{
    if (material.dispersion <= 0 || wavelength)
    {
        return wavelength;
    }

    const auto result = sampler.next1D();
    color *= colorOf(result);
    return result;
}

auto PathTracer::describeBehind(
    PathResult& result, const Ray& ray, const Hit& hit, const Vec3& fog
) const -> void
{
    if (hit.isMiss())
    {
        result.albedo = minimum(environmentColor(scene_.environment, ray.direction), Vec3{1});
        return;
    }

    const auto surface = Surface::at(scene_, ray, hit);
    const auto& material = scene_.materials[surface.material];
    result.distance = hit.distance;

    if (material.kind == MaterialKind::Boundary)
    {
        result.albedo = fog;
        return;
    }

    result.normal = surface.shading.normal;
    result.albedo =
        material.kind == MaterialKind::Glass
            ? Vec3{1}
            : textureColor(scene_, material.texture, surface.uv, surface.texturePoint());
}

auto PathTracer::survives(
    Vec3& throughput, Sampler& sampler
) -> bool
{
    const auto chance = std::min(largest(throughput), 0.95F);

    if (sampler.nextIndependent() >= chance)
    {
        return false;
    }

    throughput *= 1 / chance;
    return true;
}

auto PathTracer::across(
    const Surface& surface, const Vec3& direction, std::uint32_t media
) -> std::uint32_t
{
    if (surface.medium == none)
    {
        return media;
    }

    const auto bit = 1U << static_cast<std::uint32_t>(surface.medium);
    return dot(direction, surface.outward) < 0 ? media | bit : media & ~bit;
}

auto PathTracer::totalDensity(
    std::uint32_t media
) const -> float
{
    auto total = 0.0F;

    for (; media != 0; media &= media - 1)
    {
        total += scene_.media[static_cast<std::uint32_t>(std::countr_zero(media))].density;
    }

    return total;
}

auto PathTracer::mediumDistance(
    std::uint32_t media, Sampler& sampler
) const -> float
{
    const auto density = totalDensity(media);
    return density > 0 ? -std::log(1 - sampler.next1D()) / density
                       : std::numeric_limits<float>::infinity();
}

auto PathTracer::pickMedium(
    std::uint32_t media, Sampler& sampler
) const -> const Medium&
{
    auto index = static_cast<std::uint32_t>(std::countr_zero(media));

    if (!std::has_single_bit(media))
    {
        auto remaining = sampler.next1D() * totalDensity(media);

        for (; media != 0; media &= media - 1)
        {
            index = static_cast<std::uint32_t>(std::countr_zero(media));
            remaining -= scene_.media[index].density;

            if (remaining < 0)
            {
                break;
            }
        }
    }

    return scene_.media[index];
}

auto PathTracer::clearness(
    std::uint32_t media, float distance
) const -> Vec3
{
    if (media == 0 || !prepared_.absorbs)
    {
        return Vec3{1};
    }

    Vec3 absorption;

    for (; media != 0; media &= media - 1)
    {
        absorption += scene_.media[static_cast<std::uint32_t>(std::countr_zero(media))].absorption;
    }

    // ! an infinite distance times no absorption is not a number.
    const auto depth = std::min(distance, 1e30F);
    return {
        std::exp(-absorption.x * depth),
        std::exp(-absorption.y * depth),
        std::exp(-absorption.z * depth),
    };
}

auto PathTracer::visibility(
    const Vec3& start, const Vec3& target, std::uint32_t media
) const -> Vec3
{
    const auto toTarget = target - start;
    const auto distance = length(toTarget);
    return visibility({.origin = start, .direction = toTarget / distance}, distance, media);
}

auto PathTracer::visibility(
    Ray ray, float distance, std::uint32_t media
) const -> Vec3
{
    constexpr auto shortening = 0.9999F;
    auto remaining = distance * shortening;

    if (scene_.media.empty())
    {
        return Vec3{traversal_.isOccluded(bvh_, ray, remaining) ? 0.0F : 1.0F};
    }

    Vec3 seen{1};

    while (true)
    {
        const auto hit = traversal_.closest(bvh_, ray);
        const auto segment = std::min(hit.distance, remaining);

        if (media != 0)
        {
            seen *= clearness(media, segment) * std::exp(-totalDensity(media) * segment);
        }

        if (hit.distance >= remaining)
        {
            return seen;
        }

        const auto surface = Surface::at(scene_, ray, hit);

        if (scene_.materials[surface.material].kind != MaterialKind::Boundary)
        {
            return {};
        }

        media = across(surface, ray.direction, media);
        ray.origin = surface.leave(ray.direction).origin;
        remaining -= segment;
    }
}

auto PathTracer::lightInVolume(
    const Vec3& point, const Vec3& direction, float forward, std::uint32_t media, Sampler& sampler
) const -> DirectLight
{
    const auto light = sampleLight(prepared_, point, sampler);

    if (!light)
    {
        return {};
    }

    const auto seen =
        visibility({.origin = point, .direction = light->direction}, light->distance, media);

    const auto density = scatterDensity(dot(direction, light->direction), forward);

    return {
        .color =
            light->radiance * seen * (density * balance(light->density, density) / light->density),
        .check = checkOf(point, *light, seen),
    };
}

auto PathTracer::lightOnSurface(
    const Surface& surface, const Bsdf& bsdf, const Vec3& out, std::uint32_t media, Sampler& sampler
) const -> DirectLight
{
    const auto light = sampleLight(prepared_, surface.point, sampler);

    if (!light)
    {
        return {};
    }

    const auto in = surface.shading.toLocal(light->direction);
    const auto isTransmitted = (dot(light->direction, surface.outward) < 0) == surface.isFront;
    const auto [reflected, density] = bsdf.evaluate(out, in);

    if (!(density > 0) || isTransmitted != (in.z < 0))
    {
        return {};
    }

    if (isTransmitted)
    {
        media = across(surface, light->direction, media);
    }

    const auto shadow = surface.leave(light->direction);
    const auto seen =
        std::isinf(light->distance)
            ? visibility(shadow, light->distance, media)
            : visibility(
                  shadow.origin, surface.point + (light->direction * light->distance), media
              );

    return {
        .color = light->radiance * reflected * seen *
                 (balance(light->density, density) / light->density),
        .check = checkOf(surface.point, *light, seen),
    };
}

auto PathTracer::look(
    Ray ray
) const -> std::optional<Sight>
{
    while (true)
    {
        const auto hit = traversal_.closest(bvh_, ray);

        if (hit.isMiss())
        {
            return std::nullopt;
        }

        const auto surface = Surface::at(scene_, ray, hit);

        if (scene_.materials[surface.material].kind != MaterialKind::Boundary)
        {
            return Sight{.surface = surface, .hit = hit};
        }

        ray.origin = surface.leave(ray.direction).origin;
    }
}

} // namespace raytracer
