#include "raytracer/Scene/PreparedScene.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/CausticTarget.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/LightTree.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto mostSunShare = 0.7F;

auto averageLuminance(
    const Scene& scene, std::uint32_t index
) -> float
{
    const auto& texture = scene.textures[index];

    switch (texture.kind)
    {
    case TextureKind::Solid:
        return luminance(texture.color);

    case TextureKind::Checker:
        return (averageLuminance(scene, texture.even) + averageLuminance(scene, texture.odd)) / 2;

    case TextureKind::Noise:
    case TextureKind::Turbulence:
    case TextureKind::Marble:
    case TextureKind::Image:
        break;
    }

    return 0.5F;
}

auto isUniformlyScaled(
    const Shape& shape
) -> bool
{
    const auto x = length(shape.toWorld.x);
    const auto tolerance = x * 1e-3F;
    const auto isOrthogonal = [&](const Vec3& a, const Vec3& b) -> bool {
        return std::abs(dot(a, b)) < x * tolerance;
    };

    return std::abs(length(shape.toWorld.y) - x) < tolerance &&
           std::abs(length(shape.toWorld.z) - x) < tolerance &&
           isOrthogonal(shape.toWorld.x, shape.toWorld.y) &&
           isOrthogonal(shape.toWorld.y, shape.toWorld.z) &&
           isOrthogonal(shape.toWorld.z, shape.toWorld.x);
}

auto environmentWeights(
    const Image<Vec3>& image
) -> std::vector<float>
{
    std::vector<float> weights;
    weights.reserve(image.pixels.size());

    for (auto y = 0; y < image.size.height; ++y)
    {
        const auto row = (static_cast<float>(y) + 0.5F) / static_cast<float>(image.size.height);
        const auto sine = std::sin(pi * row);

        for (auto x = 0; x < image.size.width; ++x)
        {
            weights.push_back(luminance(image[x, y]) * sine);
        }
    }

    return weights;
}

auto emittedPowers(
    std::span<const Light> lights
) -> std::vector<float>
{
    std::vector<float> powers;
    powers.reserve(lights.size());
    auto total = 0.0F;

    for (const auto& light : lights)
    {
        if (light.kind == LightKind::Environment)
        {
            powers.push_back(total > 0 ? total : 1);
            continue;
        }

        powers.push_back(light.kind == LightKind::Sphere ? light.power * 4 : light.power);
        total += powers.back();
    }

    return powers;
}

auto mediumOf(
    const Scene& scene, const Material& material
) -> Medium
{
    const auto& color = scene.textures[material.texture].color;
    const auto absorbed = [&](float remaining) -> float {
        return -std::log(std::clamp(remaining, 1e-6F, 1.0F)) / material.clearDistance;
    };

    return {
        .density = material.cloudiness,
        .absorption = {absorbed(color.x), absorbed(color.y), absorbed(color.z)},
    };
}

auto fillLiquids(
    Scene& scene
) -> void
{
    std::vector<std::int32_t> media(scene.materials.size(), none);
    const auto white = static_cast<std::uint32_t>(scene.textures.size());

    for (auto index = std::size_t{0}; index < media.size(); ++index)
    {
        auto& material = scene.materials[index];

        if (!isLiquid(material) || scene.media.size() == Scene::mostMedia)
        {
            continue;
        }

        media[index] = static_cast<std::int32_t>(scene.media.size());
        auto medium = mediumOf(scene, material);
        medium.texture = white;
        material.texture = white;
        scene.media.push_back(medium);
    }

    if (std::ranges::all_of(media, [](std::int32_t medium) -> bool { return medium == none; }))
    {
        return;
    }

    scene.textures.emplace_back();

    for (auto& facet : scene.facetAttributes)
    {
        facet.medium = facet.medium == none ? media[facet.material] : facet.medium;
    }

    for (auto& shape : scene.shapes)
    {
        shape.medium = shape.medium == none ? media[shape.material] : shape.medium;
    }
}

} // namespace

auto PreparedScene::from(
    Scene scene
) -> PreparedScene
{
    PreparedScene result{.scene = std::move(scene)};
    auto& source = result.scene;
    auto& lights = result.lights;
    fillLiquids(source);
    result.absorbs = std::ranges::any_of(source.media, [](const Medium& medium) -> bool {
        return largestMagnitude(medium.absorption) > 0;
    });

    for (auto& material : source.materials)
    {
        material.keptShares = KeptShares::of(material);
    }

    const auto powerOf = [&](const Material& material, float area) -> float {
        return averageLuminance(source, material.texture) * material.intensity * area;
    };

    for (auto index = std::size_t{0}; index < source.facets.size(); ++index)
    {
        auto& attributes = source.facetAttributes[index];
        const auto& material = source.materials[attributes.material];

        if (material.kind != MaterialKind::Light)
        {
            continue;
        }

        const auto& facet = source.facets[index];
        const auto area = facet.area();

        if (!(area > 0))
        {
            continue;
        }

        const auto toCenter = facet.kind == FacetKind::Quad ? 1.0F / 2 : 1.0F / 3;
        attributes.light = static_cast<std::int32_t>(lights.size());
        lights.push_back({
            .kind = LightKind::Facet,
            .primitive = static_cast<std::uint32_t>(index),
            .area = area,
            .center = facet.origin + ((facet.edge1 + facet.edge2) * toCenter),
            .normal = normalize(cross(facet.edge1, facet.edge2)),
            .power = powerOf(material, area),
        });
    }

    for (auto index = std::size_t{0}; index < source.shapes.size(); ++index)
    {
        auto& shape = source.shapes[index];

        if (shape.kind != ShapeKind::Sphere || !isUniformlyScaled(shape))
        {
            continue;
        }

        const auto radius = length(shape.toWorld.x);
        shape.roundCenter = shape.toWorld.translation;
        shape.roundRadius = radius;

        const auto& material = source.materials[shape.material];

        if (material.kind != MaterialKind::Light)
        {
            continue;
        }

        const auto area = 4 * pi * radius * radius;
        shape.light = static_cast<std::int32_t>(lights.size());
        lights.push_back({
            .kind = LightKind::Sphere,
            .primitive = static_cast<std::uint32_t>(index),
            .area = area,
            .center = shape.toWorld.translation,
            .radius = radius,
            .power = powerOf(material, area) / 4,
        });
    }

    if (source.environment.image)
    {
        const auto weights = environmentWeights(*source.environment.image);
        result.environmentTexels = AliasTable(weights);

        if (const auto& sun = source.environment.sun; sun.reach > 0)
        {
            const auto sky = std::accumulate(weights.begin(), weights.end(), 0.0) * 2 * pi /
                             static_cast<double>(weights.size());
            const auto disc = luminance(sun.radiance) * sun.reach * sun.reach;
            const auto share = static_cast<float>(disc / std::max(disc + sky, 1e-12));
            result.sunShare = std::min(share, mostSunShare);
        }

        lights.push_back({.kind = LightKind::Environment});
    }

    if (!lights.empty())
    {
        if (lights.size() > mostWeighedLights)
        {
            result.lightTree = LightTree::from(source, lights);
        }

        const auto powers = emittedPowers(lights);
        result.lightChoice = AliasTable(powers);

        for (auto index = std::uint32_t{0}; index < lights.size(); ++index)
        {
            lights[index].probability = result.lightChoice.probability(index);
        }

        result.prepareCaustics();
    }

    return result;
}

auto PreparedScene::prepareCaustics() -> void
{
    causticTargets = causticTargetsOf(scene);

    if (causticTargets.empty())
    {
        return;
    }

    Bounds all;

    for (const auto& facet : scene.facets)
    {
        all.grow(facet.bounds());
    }

    for (const auto& shape : scene.shapes)
    {
        if (shape.isBounded())
        {
            all.grow(shape.bounds());
        }
    }

    reach = 2 * length(all.extent());

    if (scene.media.empty())
    {
        return;
    }

    const Light* previous = nullptr;

    for (auto& light : lights)
    {
        if (light.kind == LightKind::Environment)
        {
            continue;
        }

        const auto continues = previous != nullptr && light.kind == LightKind::Facet &&
                               previous->kind == LightKind::Facet &&
                               light.primitive == previous->primitive + 1;
        light.media = continues ? previous->media : mediaAround(light.center);
        previous = &light;
    }
}

auto PreparedScene::mediaAround(
    const Vec3& point
) const -> std::uint32_t
{
    const Ray ray{.origin = point, .direction = normalize({0.4153F, 0.7391F, 0.5302F})};
    auto mask = 0U;

    for (auto index = std::size_t{0}; index < scene.facets.size(); ++index)
    {
        const auto medium = scene.facetAttributes[index].medium;

        if (medium != none && intersectFacet(scene.facets[index], ray))
        {
            mask ^= 1U << static_cast<std::uint32_t>(medium);
        }
    }

    for (const auto& shape : scene.shapes)
    {
        if (shape.medium != none && contains(shape, point))
        {
            mask |= 1U << static_cast<std::uint32_t>(shape.medium);
        }
    }

    return mask;
}

} // namespace raytracer
