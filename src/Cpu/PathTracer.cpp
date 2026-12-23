#include "raytracer/Cpu/PathTracer.hpp"

#include "raytracer/Cpu/Bsdf.hpp"
#include "raytracer/Cpu/LightSampling.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Material.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace raytracer
{

auto PathTracer::uniformDirection(
    const Vec2& random
) -> Vec3
{
    const auto z = 1 - (2 * random.x);
    const auto radius = std::sqrt(std::max(0.0F, 1 - (z * z)));
    const auto around = pointOnCircle(random.y);
    return {radius * around.x, radius * around.y, z};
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
    return media == 0 ? std::numeric_limits<float>::infinity()
                      : -std::log(1 - sampler.next1D()) / totalDensity(media);
}

auto PathTracer::mediumColor(
    std::uint32_t media, const Vec3& point, Sampler& sampler
) const -> Vec3
{
    auto index = static_cast<std::uint32_t>(std::countr_zero(media));

    if (!std::has_single_bit(media))
    {
        auto remaining = sampler.next1D() * totalDensity(media);

        for (; media != 0; media &= media - 1)
        {
            index = static_cast<std::uint32_t>(std::countr_zero(media));
            remaining -= scene_.media[index].density;

            if (remaining <= 0)
            {
                break;
            }
        }
    }

    return textureColor(scene_, scene_.media[index].texture, {}, point);
}

auto PathTracer::visibility(
    const Vec3& start, const Vec3& target, std::uint32_t media
) const -> float
{
    const auto toTarget = target - start;
    const auto distance = length(toTarget);
    return visibility({.origin = start, .direction = toTarget / distance}, distance, media);
}

auto PathTracer::visibility(
    Ray ray, float distance, std::uint32_t media
) const -> float
{
    constexpr auto shortening = 0.9999F;
    auto remaining = distance * shortening;

    if (scene_.media.empty())
    {
        return traversal_.isOccluded(bvh_, ray, remaining) ? 0.0F : 1.0F;
    }

    auto opticalDepth = 0.0F;

    while (true)
    {
        const auto hit = traversal_.closest(bvh_, ray);
        const auto segment = std::min(hit.distance, remaining);

        if (media != 0)
        {
            opticalDepth += totalDensity(media) * segment;
        }

        if (hit.distance >= remaining)
        {
            return std::exp(-opticalDepth);
        }

        const auto surface = Surface::at(scene_, ray, hit);

        if (scene_.materials[surface.material].kind != MaterialKind::Boundary)
        {
            return 0;
        }

        media = across(surface, ray.direction, media);
        ray.origin = surface.leave(ray.direction).origin;
        remaining -= segment;
    }
}

auto PathTracer::lightInVolume(
    const Vec3& point, std::uint32_t media, Sampler& sampler
) const -> Vec3
{
    const auto light = sampleLight(prepared_, point, sampler);

    if (!light)
    {
        return {};
    }

    const auto seen =
        visibility({.origin = point, .direction = light->direction}, light->distance, media);

    return light->radiance *
           (seen * uniformDensity * balance(light->density, uniformDensity) / light->density);
}

auto PathTracer::lightOnSurface(
    const Surface& surface, const Bsdf& bsdf, const Vec3& out, std::uint32_t media, Sampler& sampler
) const -> Vec3
{
    const auto light = sampleLight(prepared_, surface.point, sampler);

    if (!light || (dot(light->direction, surface.outward) < 0) == surface.isFront)
    {
        return {};
    }

    const auto [reflected, density] = bsdf.evaluate(out, surface.shading.toLocal(light->direction));

    if (!(density > 0))
    {
        return {};
    }

    const auto shadow = surface.leave(light->direction);
    const auto seen =
        std::isinf(light->distance)
            ? visibility(shadow, light->distance, media)
            : visibility(
                  shadow.origin, surface.point + (light->direction * light->distance), media
              );

    return light->radiance * reflected * (seen * balance(light->density, density) / light->density);
}

} // namespace raytracer
