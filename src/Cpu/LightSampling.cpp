#include "raytracer/Cpu/LightSampling.hpp"

#include "raytracer/Cpu/LightChoice.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

// ! a shadow ray stops short of a sphere light, or rounding makes the light shadow itself.
constexpr auto sphereMargin = 1e-3F;

// * 1 - cos without the loss of precision of small angles.
auto capHeight(
    float sineSquared
) -> float
{
    return sineSquared / (1 + std::sqrt(1 - sineSquared));
}

auto sampleFacet(
    const PreparedScene& prepared,
    const Light& light,
    float probability,
    const Vec3& from,
    const Vec2& random
) -> std::optional<LightSample>
{
    const auto& facet = prepared.scene.facets[light.primitive];
    const auto& attributes = prepared.scene.facetAttributes[light.primitive];
    auto [u, v] = random;

    if (facet.kind == FacetKind::Triangle)
    {
        const auto root = std::sqrt(random.x);
        u = 1 - root;
        v = random.y * root;
    }

    const auto point = facet.origin + (facet.edge1 * u) + (facet.edge2 * v);
    const auto normal = normalize(cross(facet.edge1, facet.edge2));
    const auto toLight = point - from;
    const auto distanceSquared = dot(toLight, toLight);
    const auto distance = std::sqrt(distanceSquared);
    const auto direction = toLight / distance;
    const auto cosine = -dot(direction, normal);

    if (!(cosine > 1e-6F))
    {
        return std::nullopt;
    }

    const auto& [a, b, c] = attributes.uvs;
    const Vec2 uv{
        .x = a.x + (u * (b.x - a.x)) + (v * (c.x - a.x)),
        .y = a.y + (u * (b.y - a.y)) + (v * (c.y - a.y)),
    };
    const auto& material = prepared.scene.materials[attributes.material];

    return LightSample{
        .direction = direction,
        .distance = distance,
        .radiance = textureColor(prepared.scene, material.texture, uv, point) * material.intensity,
        .density = probability * distanceSquared / (cosine * light.area),
    };
}

auto sampleSphere(
    const PreparedScene& prepared,
    const Light& light,
    float probability,
    const Vec3& from,
    const Vec2& random
) -> std::optional<LightSample>
{
    const auto toCenter = light.center - from;
    const auto distanceSquared = dot(toCenter, toCenter);
    const auto radiusSquared = light.radius * light.radius;

    if (distanceSquared <= radiusSquared)
    {
        return std::nullopt;
    }

    const auto distance = std::sqrt(distanceSquared);
    const auto cap = capHeight(radiusSquared / distanceSquared);
    const auto height = random.x * cap;
    const auto cosine = 1 - height;
    const auto sineSquared = height * (2 - height);
    const auto sine = std::sqrt(sineSquared);
    const auto around = pointOnCircle(random.y);
    const auto direction =
        Basis::around(toCenter / distance).toWorld({sine * around.x, sine * around.y, cosine});
    const auto inside = std::max(0.0F, radiusSquared - (distanceSquared * sineSquared));
    const auto reach = (distance * cosine) - std::sqrt(inside);

    const auto& shape = prepared.scene.shapes[light.primitive];
    const auto& material = prepared.scene.materials[shape.material];
    const auto located =
        shapePointAt(shape, from + (direction * reach), !prepared.scene.images.empty());

    return LightSample{
        .direction = direction,
        .distance = std::max(0.0F, reach - (light.radius * sphereMargin)),
        .radiance = textureColor(prepared.scene, material.texture, located.uv, located.position) *
                    material.intensity,
        .density = probability / (2 * pi * cap),
    };
}

// * chances to pick a direction by its texel, or by the disc of the sun.
auto densityTowards(
    const PreparedScene& prepared, Extent size, const Vec3& direction, std::uint32_t texel
) -> float
{
    const auto& sun = prepared.scene.environment.sun;
    const auto sine = std::sqrt(std::max(0.0F, 1 - (direction.y * direction.y)));
    const auto density = prepared.environmentTexels.probability(texel) *
                         static_cast<float>(size.area()) / (2 * pi * pi * std::max(sine, 1e-6F));
    const auto disc = sun.contains(direction) ? 1 / (pi * sun.reach * sun.reach) : 0;

    return (density * (1 - prepared.sunShare)) + (disc * prepared.sunShare);
}

auto sampleSun(
    const Sun& sun, const Vec2& random
) -> Vec3
{
    // * the height of a cap is half of the square of its reach.
    const auto height = random.x * sun.reach * sun.reach / 2;
    const auto sine = std::sqrt(height * (2 - height));
    const auto around = pointOnCircle(random.y);
    return Basis::around(sun.direction).toWorld({sine * around.x, sine * around.y, 1 - height});
}

auto sampleEnvironment(
    const PreparedScene& prepared, const Image<Vec3>& image, float probability, Sampler& sampler
) -> LightSample
{
    const auto& environment = prepared.scene.environment;
    const auto& size = image.size;

    if (prepared.sunShare > 0 && sampler.next1D() < prepared.sunShare)
    {
        const auto direction = sampleSun(environment.sun, sampler.next2D());
        const auto texel = environmentTexel(size, environment.rotation, direction);

        return {
            .direction = direction,
            .distance = infinity,
            .radiance = environmentColor(environment, direction),
            .density = probability * densityTowards(prepared, size, direction, texel),
        };
    }

    const auto width = static_cast<std::uint32_t>(size.width);
    const auto texel = prepared.environmentTexels.pick(sampler.next1D());
    const auto random = sampler.next2D();
    const auto line = texel / width;
    const auto column =
        (static_cast<float>(texel % width) + random.x) / static_cast<float>(size.width);
    const auto row = (static_cast<float>(line) + random.y) / static_cast<float>(size.height);

    const auto azimuth = (column - 0.5F - (environment.rotation / 360)) * 2 * pi;
    const auto inclination = row * pi;
    const auto sine = std::sin(inclination);
    const Vec3 direction{
        sine * std::cos(azimuth), std::cos(inclination), -sine * std::sin(azimuth)};

    return {
        .direction = direction,
        .distance = infinity,
        .radiance = environmentColor(environment, direction),
        .density = probability * densityTowards(prepared, size, direction, texel),
    };
}

} // namespace

auto sampleLight(
    const PreparedScene& prepared, const Vec3& from, Sampler& sampler
) -> std::optional<LightSample>
{
    const auto choice = chooseLight(prepared, from, sampler);
    return choice ? sampleLight(prepared, *choice, from, sampler) : std::nullopt;
}

auto sampleLight(
    const PreparedScene& prepared, const LightChoice& choice, const Vec3& from, Sampler& sampler
) -> std::optional<LightSample>
{
    const auto [index, probability] = choice;
    const auto& light = prepared.lights[index];

    switch (light.kind)
    {
    case LightKind::Facet:
        return sampleFacet(prepared, light, probability, from, sampler.next2D());

    case LightKind::Sphere:
        return sampleSphere(prepared, light, probability, from, sampler.next2D());

    case LightKind::Environment:
        if (const auto& image = prepared.scene.environment.image)
        {
            return sampleEnvironment(prepared, *image, probability, sampler);
        }
    }

    return std::nullopt;
}

auto lightDensity(
    const PreparedScene& prepared, const Vec3& from, const Vec3& direction, const Surface& surface
) -> float
{
    if (surface.light == none)
    {
        return 0;
    }

    const auto index = static_cast<std::size_t>(surface.light);
    const auto& light = prepared.lights[index];
    const auto probability = lightProbability(prepared, index, from);

    if (light.kind == LightKind::Sphere)
    {
        const auto toCenter = light.center - from;
        const auto sineSquared = light.radius * light.radius / dot(toCenter, toCenter);

        return sineSquared < 1 ? probability / (2 * pi * capHeight(sineSquared)) : 0;
    }

    const auto toLight = surface.point - from;
    const auto cosine = std::abs(dot(direction, surface.outward));

    return probability * dot(toLight, toLight) / (std::max(cosine, 1e-6F) * light.area);
}

auto environmentDensity(
    const PreparedScene& prepared, const Vec3& from, const Vec3& direction
) -> float
{
    const auto& environment = prepared.scene.environment;

    if (!environment.image)
    {
        return 0;
    }

    return lightProbability(prepared, prepared.lights.size() - 1, from) *
           densityTowards(
               prepared,
               environment.image->size,
               direction,
               environmentTexel(environment.image->size, environment.rotation, direction)
           );
}

} // namespace raytracer
