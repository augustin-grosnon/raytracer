#include "raytracer/Scene/CausticTarget.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto mostTargets = std::size_t{16};

auto targetAround(
    const Bounds& bounds
) -> CausticTarget
{
    return {.center = bounds.center(), .radius = length(bounds.extent()) / 2};
}

} // namespace

auto causticTargetsOf(
    const Scene& scene
) -> std::vector<CausticTarget>
{
    std::vector<CausticTarget> targets;
    Bounds all;

    const auto add = [&](const Bounds& bounds, const CausticTarget& target) -> void {
        all.grow(bounds);
        targets.push_back(target);
    };

    for (const auto& shape : scene.shapes)
    {
        if (!isFocusing(scene.materials[shape.material]))
        {
            continue;
        }

        if (!shape.isBounded())
        {
            return {};
        }

        const auto bounds = shape.bounds();
        add(bounds,
            shape.isRound()
                ? CausticTarget{.center = shape.roundCenter, .radius = shape.roundRadius}
                : targetAround(bounds));
    }

    // * the facets of an object follow each other and share a material.
    constexpr auto noMaterial = std::numeric_limits<std::uint32_t>::max();
    Bounds object;
    auto material = noMaterial;

    const auto finish = [&] -> void {
        if (material != noMaterial)
        {
            add(object, targetAround(object));
        }

        object = {};
        material = noMaterial;
    };

    for (auto index = std::size_t{0}; index < scene.facets.size(); ++index)
    {
        const auto current = scene.facetAttributes[index].material;

        if (material != noMaterial && current != material)
        {
            finish();
        }

        if (isFocusing(scene.materials[current]))
        {
            material = current;
            object.grow(scene.facets[index].bounds());
        }
    }

    finish();

    if (targets.size() > mostTargets)
    {
        return {targetAround(all)};
    }

    return targets;
}

} // namespace raytracer
