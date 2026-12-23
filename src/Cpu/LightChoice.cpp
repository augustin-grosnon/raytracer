#include "raytracer/Cpu/LightChoice.hpp"

#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/LightTree.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace raytracer
{

namespace
{

auto weightOf(
    const Light& light, const Vec3& from
) -> float
{
    const auto toLight = light.center - from;
    const auto distanceSquared = dot(toLight, toLight);

    if (light.kind == LightKind::Sphere)
    {
        return light.power / std::max(distanceSquared, light.radius * light.radius);
    }

    const auto height = -dot(toLight, light.normal);

    if (light.kind == LightKind::Environment || height <= 0)
    {
        return 0;
    }

    constexpr auto smallestCosine = 0.1F;
    const auto cosine = std::max(height / std::sqrt(distanceSquared), smallestCosine);
    return light.power * cosine / std::max(distanceSquared, light.area);
}

struct Weights
{
    std::array<float, mostWeighedLights> values{};
    float total = 0;

    Weights(
        std::span<const Light> lights, const Vec3& from
    )
    {
        for (auto index = std::size_t{0}; index < lights.size(); ++index)
        {
            values[index] = weightOf(lights[index], from);
            total += values[index];
        }

        if (lights.back().kind == LightKind::Environment)
        {
            const auto weight = total > 0 ? total : 1;
            values[lights.size() - 1] = weight;
            total += weight;
        }
    }
};

// * the environment takes half of the samples, like with few lights.
auto treeShare(
    const PreparedScene& prepared, const Vec3& from
) -> float
{
    if (prepared.lights.back().kind != LightKind::Environment)
    {
        return 1;
    }

    return prepared.lightTree.nodes.front().importance(from) > 0 ? 0.5F : 0.0F;
}

// * the chance to go to the first child, or nothing when neither child sends light.
auto firstShare(
    const PreparedScene& prepared, const LightNode& node, const Vec3& from
) -> std::optional<float>
{
    const auto first = prepared.lightTree.nodes[node.next].importance(from);
    const auto total = first + prepared.lightTree.nodes[node.next + 1].importance(from);
    return total > 0 ? std::optional(first / total) : std::nullopt;
}

auto chooseInTree(
    const PreparedScene& prepared, const Vec3& from, float random
) -> std::optional<LightChoice>
{
    auto probability = treeShare(prepared, from);

    if (random >= probability)
    {
        return LightChoice{.index = prepared.lights.size() - 1, .probability = 1 - probability};
    }

    random /= probability;
    const auto* node = &prepared.lightTree.nodes.front();

    while ((node->next & LightNode::leafBit) == 0)
    {
        const auto first = firstShare(prepared, *node, from);

        if (!first)
        {
            return std::nullopt;
        }

        const auto isSecond = random >= *first;
        const auto share = isSecond ? 1 - *first : *first;
        random = std::min((isSecond ? random - *first : random) / share, 0x1.fffffep-1F);
        probability *= share;
        node = &prepared.lightTree.nodes[node->next + (isSecond ? 1 : 0)];
    }

    const auto first = node->next & ~LightNode::leafBit;
    const auto position = random * static_cast<float>(node->count);
    const auto picked = std::min(static_cast<std::uint32_t>(position), node->count - 1);
    const auto& choices = prepared.lightTree.choices;
    const auto& entry = choices[first + picked];
    const auto index =
        first + (position - static_cast<float>(picked) < entry.threshold ? picked : entry.alias);

    return LightChoice{.index = index, .probability = probability * choices[index].probability};
}

auto probabilityInTree(
    const PreparedScene& prepared, std::size_t index, const Vec3& from
) -> float
{
    const auto& light = prepared.lights[index];
    const auto share = treeShare(prepared, from);

    if (light.kind == LightKind::Environment)
    {
        return 1 - share;
    }

    auto probability = share;
    auto trail = light.trail;
    const auto* node = &prepared.lightTree.nodes.front();

    while ((node->next & LightNode::leafBit) == 0)
    {
        const auto first = firstShare(prepared, *node, from);

        if (!first)
        {
            return 0;
        }

        const auto isSecond = (trail & 1) != 0;
        probability *= isSecond ? 1 - *first : *first;
        node = &prepared.lightTree.nodes[node->next + (isSecond ? 1 : 0)];
        trail >>= 1;
    }

    return probability * prepared.lightTree.choices[index].probability;
}

} // namespace

auto chooseLight(
    const PreparedScene& prepared, const Vec3& from, Sampler& sampler
) -> std::optional<LightChoice>
{
    const auto& lights = prepared.lights;

    if (lights.size() <= 1)
    {
        return lights.empty() ? std::nullopt : std::optional(LightChoice{});
    }

    const auto random = sampler.next1D();

    if (lights.size() > mostWeighedLights)
    {
        return chooseInTree(prepared, from, random);
    }

    const Weights weights(lights, from);
    auto left = random * weights.total;
    std::optional<LightChoice> result;

    for (auto index = std::size_t{0}; index < lights.size(); ++index)
    {
        if (const auto weight = weights.values[index]; weight > 0)
        {
            result = {.index = index, .probability = weight / weights.total};
            left -= weight;

            if (left < 0)
            {
                break;
            }
        }
    }

    return result;
}

auto lightProbability(
    const PreparedScene& prepared, std::size_t index, const Vec3& from
) -> float
{
    const auto& lights = prepared.lights;

    if (lights.size() == 1)
    {
        return 1;
    }

    if (lights.size() > mostWeighedLights)
    {
        return probabilityInTree(prepared, index, from);
    }

    const Weights weights(lights, from);
    return weights.total > 0 ? weights.values[index] / weights.total : 0;
}

} // namespace raytracer
