#include "raytracer/Cpu/Bsdf.hpp"
#include "raytracer/Cpu/LightSampling.hpp"
#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/LightGrid.hpp"
#include "raytracer/Scene/CausticTarget.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <optional>
#include <span>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

auto capOf(
    const CausticTarget& target, const Vec3& from
) -> float
{
    const auto offset = target.center - from;
    const auto sineSquared = target.radius * target.radius / dot(offset, offset);
    return sineSquared < 1 ? sineSquared / (1 + std::sqrt(1 - sineSquared)) : 2;
}

auto directionTo(
    const CausticTarget& target, const Vec3& from, const Vec2& random
) -> Vec3
{
    const auto cosine = 1 - (random.x * capOf(target, from));
    const auto sine = std::sqrt(std::max(0.0F, 1 - (cosine * cosine)));
    const auto around = pointOnCircle(random.y);
    return Basis::around(normalize(target.center - from))
        .toWorld({sine * around.x, sine * around.y, cosine});
}

auto densityTowards(
    const CausticTarget& target, const Vec3& from, const Vec3& direction
) -> float
{
    const auto cap = capOf(target, from);
    return dot(direction, normalize(target.center - from)) >= 1 - cap - 1e-6F ? 1 / (2 * pi * cap)
                                                                              : 0;
}

auto addAtomically(
    Vec4& pixel, const Vec3& light
) -> void
{
    if (std::isfinite(light.x + light.y + light.z))
    {
        std::atomic_ref(pixel.x).fetch_add(light.x, std::memory_order_relaxed);
        std::atomic_ref(pixel.y).fetch_add(light.y, std::memory_order_relaxed);
        std::atomic_ref(pixel.z).fetch_add(light.z, std::memory_order_relaxed);
    }
}

struct Reflection
{
    Vec3 value;
    Vec3 start;
    std::uint32_t media = 0;
};

struct Emission
{
    Ray ray;
    Vec3 flux;
};

auto fromFacet(
    const PreparedScene& prepared, const Light& light, std::size_t aimed, Sampler& sampler
) -> std::optional<Emission>
{
    const auto& facet = prepared.scene.facets[light.primitive];
    const auto& attributes = prepared.scene.facetAttributes[light.primitive];
    auto [u, v] = sampler.next2D();

    if (facet.kind == FacetKind::Triangle)
    {
        const auto root = std::sqrt(u);
        v *= root;
        u = 1 - root;
    }

    const auto point = facet.origin + (facet.edge1 * u) + (facet.edge2 * v);
    const auto direction = directionTo(prepared.causticTargets[aimed], point, sampler.next2D());
    const auto cosine = dot(direction, light.normal);

    if (!(cosine > 0))
    {
        return std::nullopt;
    }

    auto density = 0.0F;

    for (const auto& target : prepared.causticTargets)
    {
        density += densityTowards(target, point, direction);
    }

    const auto& [a, b, c] = attributes.uvs;
    const Vec2 uv{
        .x = a.x + (u * (b.x - a.x)) + (v * (c.x - a.x)),
        .y = a.y + (u * (b.y - a.y)) + (v * (c.y - a.y))};
    const auto& material = prepared.scene.materials[attributes.material];

    return Emission{
        .ray =
            {.origin = offsetPoint(point, light.normal, direction, largestMagnitude(point)),
             .direction = direction},
        .flux = textureColor(prepared.scene, material.texture, uv, point) *
                (material.intensity * cosine * light.area / density),
    };
}

struct Facing
{
    Vec3 middle;
    float edge = 0;
};

auto facingPart(
    const Light& light, const CausticTarget& target
) -> Facing
{
    const auto offset = target.center - light.center;
    const auto gap = std::max(length(offset), 1e-6F * light.radius);

    return {
        .middle = dot(offset, offset) > 0 ? normalize(offset) : Vec3{0, 1, 0},
        .edge = std::clamp((light.radius - target.radius) / gap, -1.0F, 1.0F),
    };
}

auto fromSphere(
    const PreparedScene& prepared, const Light& light, std::size_t aimed, Sampler& sampler
) -> std::optional<Emission>
{
    const auto random = sampler.next2D();
    const auto around = pointOnCircle(random.y);
    const auto part = facingPart(light, prepared.causticTargets[aimed]);
    const auto facing = 1 - (random.x * (1 - part.edge));
    const auto sine = std::sqrt(std::max(0.0F, 1 - (facing * facing)));
    const auto outward =
        Basis::around(part.middle).toWorld({sine * around.x, sine * around.y, facing});
    const auto point = light.center + (outward * light.radius);
    const auto direction = directionTo(prepared.causticTargets[aimed], point, sampler.next2D());
    const auto cosine = dot(direction, outward);

    if (!(cosine > 0))
    {
        return std::nullopt;
    }

    auto density = 0.0F;

    for (const auto& target : prepared.causticTargets)
    {
        const auto [middle, edge] = facingPart(light, target);

        if (dot(outward, middle) >= edge - 1e-6F)
        {
            density += densityTowards(target, point, direction) * 2 / (1 - edge);
        }
    }

    const auto& shape = prepared.scene.shapes[light.primitive];
    const auto& material = prepared.scene.materials[shape.material];
    const auto located = shapePointAt(shape, point, !prepared.scene.images.empty());

    return Emission{
        .ray =
            {.origin = offsetPoint(
                 point, outward, direction, std::max(largestMagnitude(point), light.radius)
             ),
             .direction = direction},
        .flux = textureColor(prepared.scene, material.texture, located.uv, point) *
                (material.intensity * cosine * light.area / density),
    };
}

auto fromEnvironment(
    const PreparedScene& prepared, std::size_t index, std::size_t aimed, Sampler& sampler
) -> std::optional<Emission>
{
    const auto light = sampleLight(prepared, {.index = index}, Vec3{}, sampler);

    if (!light)
    {
        return std::nullopt;
    }

    const auto& target = prepared.causticTargets[aimed];
    const auto random = sampler.next2D();
    const auto around = pointOnCircle(random.y);
    const auto radius = std::sqrt(random.x) * target.radius;
    const auto middle =
        target.center +
        Basis::around(light->direction).toWorld({radius * around.x, radius * around.y, 0});
    auto density = 0.0F;

    for (const auto& other : prepared.causticTargets)
    {
        const auto offset = other.center - middle;
        const auto along = dot(offset, light->direction);
        const auto radiusSquared = other.radius * other.radius;

        if (dot(offset, offset) - (along * along) <= radiusSquared * 1.0001F)
        {
            density += 1 / (pi * radiusSquared);
        }
    }

    return Emission{
        .ray =
            {.origin = middle + (light->direction * prepared.reach),
             .direction = -light->direction},
        .flux = light->radiance / (light->density * density),
    };
}

auto emit(
    const PreparedScene& prepared, std::size_t index, std::size_t aimed, Sampler& sampler
) -> std::optional<Emission>
{
    const auto& light = prepared.lights[index];

    switch (light.kind)
    {
    case LightKind::Facet:
        return fromFacet(prepared, light, aimed, sampler);

    case LightKind::Sphere:
        return fromSphere(prepared, light, aimed, sampler);

    case LightKind::Environment:
        return fromEnvironment(prepared, index, aimed, sampler);
    }

    return std::nullopt;
}

} // namespace

auto PathTracer::traceCaustic(
    const CameraRays& camera,
    Extent size,
    Sampler& sampler,
    std::span<Vec4> pixels,
    const std::function<void(const PathVertex&)>& observe,
    LightGrid* grid
) const -> void
{
    const auto& targets = prepared_.causticTargets;
    const auto count = static_cast<float>(targets.size());
    const auto index = prepared_.lightChoice.pick(sampler.next1D());
    const auto aimed =
        std::min(static_cast<std::size_t>(sampler.next1D() * count), targets.size() - 1);
    const auto& light = prepared_.lights[index];

    const auto emission = emit(prepared_, index, aimed, sampler);

    if (!emission)
    {
        return;
    }

    auto ray = emission->ray;
    auto flux = emission->flux * (count / light.probability);
    auto media = light.media;
    Vec3 throughput{1};
    std::optional<float> wavelength;
    auto isFocused = false;

    const auto report = [&](PathVertex vertex) -> void {
        if (observe)
        {
            vertex.throughput = throughput;
            observe(vertex);
        }
    };

    report({.event = PathEvent::Light, .point = ray.origin});

    const auto connect = [&](const Vec3& point, const auto& reflect) -> void {
        const auto lens = sampler.next2D();
        const auto view = camera.towards(point, lens, size);

        if (!view)
        {
            return;
        }

        const auto toCamera = view->origin - point;
        const auto direction = normalize(toCamera);
        const auto [value, start, around] = reflect(direction);

        if (!(largest(value) > 0))
        {
            return;
        }

        const auto seen = visibility(start, view->origin, around);

        report({
            .event = PathEvent::Escape,
            .point = point,
            .check = {.target = view->origin, .isMade = true, .isReached = largest(seen) > 0},
        });

        if (largest(seen) > 0)
        {
            addAtomically(pixels[view->pixel], flux * throughput * value * seen * view->weight);
        }
    };

    for (auto bounce = 0; bounce + 1 < scene_.settings.depth;)
    {
        const auto hit = traversal_.closest(bvh_, ray);

        const auto distance = mediumDistance(media, sampler);
        throughput *= clearness(media, std::min(distance, hit.distance));

        if (distance < hit.distance)
        {
            if (!isFocused)
            {
                return;
            }

            const auto point = ray.at(distance);
            const auto& medium = pickMedium(media, sampler);
            report({.event = PathEvent::Volume, .point = point});

            if (grid != nullptr)
            {
                grid->addToFog(point, flux * throughput / totalDensity(media), sampler);
            }

            throughput *= textureColor(scene_, medium.texture, {}, point);
            connect(point, [&](const Vec3& direction) -> Reflection {
                const auto density = scatterDensity(dot(ray.direction, direction), medium.forward);
                return {.value = Vec3{density}, .start = point, .media = media};
            });
            ray = {
                .origin = point,
                .direction = scatter(ray.direction, medium.forward, sampler.next2D()),
            };
        }
        else if (hit.isMiss())
        {
            return;
        }
        else
        {
            const auto surface = Surface::at(scene_, ray, hit);
            const auto& material = scene_.materials[surface.material];

            if (material.kind == MaterialKind::Boundary)
            {
                media = across(surface, ray.direction, media);
                ray.origin = surface.leave(ray.direction).origin;
                continue;
            }

            if (material.kind == MaterialKind::Light)
            {
                return;
            }

            auto color = textureColor(scene_, material.texture, surface.uv, surface.texturePoint());
            const auto split = splitColors(material, color, wavelength, sampler);
            const auto bsdf = Bsdf::from(material, color, surface.isFront, split);
            const auto toLight = -ray.direction;
            const auto in = surface.shading.toLocal(toLight);
            const auto arrival = std::abs(dot(toLight, surface.outward));

            report({
                .event = bsdf.isFocusing ? PathEvent::Specular : PathEvent::Scatter,
                .material = surface.material,
                .point = surface.point,
                .normal = surface.outward,
            });

            if (!bsdf.isFocusing)
            {
                if (!isFocused)
                {
                    return;
                }

                if (grid != nullptr && bsdf.hasBase() && in.z > 0)
                {
                    const auto facing = surface.isFront ? surface.outward : -surface.outward;
                    grid->addToSurface(
                        surface.point,
                        facing,
                        flux * throughput * (bsdf.enteringBase(in) * in.z / arrival),
                        sampler
                    );
                }

                connect(surface.point, [&](const Vec3& direction) -> Reflection {
                    const auto isTransmitted =
                        (dot(direction, surface.outward) < 0) == surface.isFront;
                    const auto out = surface.shading.toLocal(direction);

                    if (isTransmitted != (out.z < 0))
                    {
                        return {};
                    }

                    const auto value =
                        isTransmitted ? bsdf.turned().evaluate(-out, -in) : bsdf.evaluate(out, in);
                    const auto share = 1 - bsdf.sharpCoatShareOf(out, in);

                    return {
                        .value = value.reflected *
                                 (share * std::abs(dot(direction, surface.outward)) / arrival),
                        .start = surface.leave(direction).origin,
                        .media = isTransmitted ? across(surface, direction, media) : media,
                    };
                });
            }
            else
            {
                isFocused = true;
            }

            const auto sample = bsdf.sample(in, sampler);

            if (!sample)
            {
                return;
            }

            const auto direction = normalize(surface.shading.toWorld(sample->direction));
            const auto isTransmitted = sample->direction.z < 0;

            if (isTransmitted != ((dot(direction, surface.outward) < 0) == surface.isFront))
            {
                return;
            }

            if (isTransmitted)
            {
                wavelength = split;
                flux *= bsdf.crossingGain();
                media = across(surface, direction, media);
            }

            // * light and camera paths see a smoothed normal differently, from Veach 1997.
            const auto correction = in.z * std::abs(dot(direction, surface.outward)) /
                                    (arrival * std::abs(sample->direction.z));
            throughput *= sample->weight * correction;
            ray = surface.leave(direction);
        }

        if (++bounce > roulettePatience && !survives(throughput, sampler))
        {
            return;
        }
    }
}

} // namespace raytracer
