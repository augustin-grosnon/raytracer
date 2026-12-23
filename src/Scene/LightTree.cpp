#include "raytracer/Scene/LightTree.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto binCount = std::size_t{12};
constexpr auto deepest = 31;

// * the cosine of an angle minus another, or 1 when nothing is left.
auto cosineOfGap(
    float cosine, float other
) -> float
{
    return cosine >= other ? 1.0F
                           : (cosine * other) + (std::sqrt(std::max(0.0F, 1 - (cosine * cosine))) *
                                                 std::sqrt(std::max(0.0F, 1 - (other * other))));
}

struct Cone
{
    Vec3 axis{0, 1, 0};
    float spread = -1;

    auto grow(
        const Cone& other
    ) -> void
    {
        if (other.spread < 0)
        {
            return;
        }

        if (spread < 0)
        {
            *this = other;
            return;
        }

        const auto between = std::acos(std::clamp(dot(axis, other.axis), -1.0F, 1.0F));

        if (std::min(between + other.spread, pi) <= spread)
        {
            return;
        }

        if (std::min(between + spread, pi) <= other.spread)
        {
            *this = other;
            return;
        }

        const auto wider = (spread + between + other.spread) / 2;
        const auto around = cross(axis, other.axis);

        if (wider >= pi || !(dot(around, around) > 0))
        {
            spread = pi;
            return;
        }

        const auto turn = wider - spread;
        axis =
            normalize((axis * std::cos(turn)) + (cross(normalize(around), axis) * std::sin(turn)));
        spread = wider;
    }

    [[nodiscard]] auto measure() const -> float
    {
        const auto reach = std::min(spread + (pi / 2), pi);
        const auto sine = std::sin(spread);
        const auto cosine = std::cos(spread);

        return (2 * pi * (1 - cosine)) + (pi / 2 *
                                          ((2 * reach * sine) - std::cos(spread - (2 * reach)) -
                                           (2 * spread * sine) + cosine));
    }
};

struct Group
{
    Bounds bounds;
    Cone cone;
    float power = 0;
    float area = 0;

    auto grow(
        const Group& other
    ) -> void
    {
        bounds.grow(other.bounds);
        cone.grow(other.cone);
        power += other.power;
        area += other.area;
    }

    // * the lamps cover their bounds, so they are one surface and not scattered lamps.
    [[nodiscard]] auto isSolid() const -> bool
    {
        constexpr auto smallestCover = 0.2F;
        return area > smallestCover * 2 * bounds.halfArea();
    }

    [[nodiscard]] auto cost() const -> float
    {
        const auto extent = bounds.extent();
        return power > 0 ? power * cone.measure() * dot(extent, extent) : 0;
    }
};

struct Item
{
    Group group;
    Light light;
};

class Builder
{
public:

    auto fill(
        std::size_t index, std::span<Item> items, int depth, std::uint32_t trail
    ) -> void
    {
        Group all;

        for (const auto& item : items)
        {
            all.grow(item.group);
        }

        auto& nodes = result.nodes;
        auto& node = nodes[index];
        node = {
            .center = all.bounds.center(),
            .radius = length(all.bounds.extent()) / 2,
            .axis = all.cone.axis,
            .spreadCosine = std::cos(all.cone.spread),
            .power = all.power,
        };

        if (items.size() == 1 || all.isSolid() || !(all.power > 0))
        {
            node.next = LightNode::leafBit | static_cast<std::uint32_t>(lights.size());
            node.count = static_cast<std::uint32_t>(items.size());
            std::vector<float> powers;

            for (auto& item : items)
            {
                item.light.trail = trail;
                lights.push_back(item.light);
                powers.push_back(item.light.power);
            }

            result.choices.append_range(AliasTable(powers).entries());
            return;
        }

        const auto first = nodes.size();
        node.next = static_cast<std::uint32_t>(first);
        nodes.resize(first + 2);

        const auto middle = split(items, depth);
        fill(first, items.first(middle), depth + 1, trail);
        fill(first + 1, items.subspan(middle), depth + 1, trail | (1U << depth));
    }

    LightTree result{.nodes = std::vector<LightNode>(1), .choices = {}};
    std::vector<Light> lights;

private:

    [[nodiscard]] static auto split(
        std::span<Item> items, int depth
    ) -> std::size_t
    {
        Bounds centers;

        for (const auto& item : items)
        {
            centers.grow(item.light.center);
        }

        const auto binOf = [&](const Item& item, std::size_t axis) -> std::size_t {
            const auto share =
                (item.light.center[axis] - centers.lower[axis]) / centers.extent()[axis];
            return std::min(static_cast<std::size_t>(share * binCount), binCount - 1);
        };

        auto lowest = std::numeric_limits<float>::infinity();
        auto bestAxis = std::size_t{0};
        auto bestBin = std::size_t{0};

        for (auto axis = std::size_t{0}; axis < 3; ++axis)
        {
            if (!(centers.extent()[axis] > 0))
            {
                continue;
            }

            std::array<Group, binCount> bins;

            for (const auto& item : items)
            {
                bins[binOf(item, axis)].grow(item.group);
            }

            for (auto bin = std::size_t{0}; bin + 1 < binCount; ++bin)
            {
                Group left;
                Group right;

                for (auto other = std::size_t{0}; other < binCount; ++other)
                {
                    (other <= bin ? left : right).grow(bins[other]);
                }

                if (const auto cost = left.cost() + right.cost();
                    left.power > 0 && right.power > 0 && cost < lowest)
                {
                    lowest = cost;
                    bestAxis = axis;
                    bestBin = bin;
                }
            }
        }

        // ! a trail has one bit per level, so the last levels must halve what is left.
        const auto mustHalve = depth + std::bit_width(items.size()) >= deepest;

        if (!mustHalve && std::isfinite(lowest))
        {
            const auto right = std::ranges::partition(items, [&](const Item& item) -> bool {
                return binOf(item, bestAxis) <= bestBin;
            });
            return items.size() - right.size();
        }

        return items.size() / 2;
    }
};

} // namespace

auto LightNode::importance(
    const Vec3& from
) const -> float
{
    const auto offset = from - center;
    const auto distanceSquared = dot(offset, offset);
    const auto radiusSquared = radius * radius;

    if (distanceSquared <= radiusSquared)
    {
        return power / radiusSquared;
    }

    const auto cosine = dot(axis, offset) / std::sqrt(distanceSquared);
    const auto outside = spreadCosine <= -1 ? 1.0F : cosineOfGap(cosine, spreadCosine);
    const auto closest = cosineOfGap(outside, std::sqrt(1 - (radiusSquared / distanceSquared)));

    return power * std::max(closest, 0.0F) / distanceSquared;
}

auto LightTree::from(
    Scene& scene, std::vector<Light>& lights
) -> LightTree
{
    std::vector<Item> items;
    items.reserve(lights.size());

    for (const auto& light : lights)
    {
        Group group{.power = light.power, .area = light.area};

        if (light.kind == LightKind::Environment)
        {
            continue;
        }

        if (light.kind == LightKind::Sphere)
        {
            group.bounds.grow(light.center - Vec3{light.radius});
            group.bounds.grow(light.center + Vec3{light.radius});
            group.cone.spread = pi;
        }
        else
        {
            group.bounds = scene.facets[light.primitive].bounds();
            group.cone = {.axis = light.normal, .spread = 0};
        }

        items.push_back({.group = group, .light = light});
    }

    Builder builder;
    builder.fill(0, items, 0, 0);
    std::ranges::copy(builder.lights, lights.begin());

    for (auto index = std::size_t{0}; index < items.size(); ++index)
    {
        const auto& light = lights[index];
        auto& reference = light.kind == LightKind::Sphere
                              ? scene.shapes[light.primitive].light
                              : scene.facetAttributes[light.primitive].light;
        reference = static_cast<std::int32_t>(index);
    }

    return std::move(builder.result);
}

} // namespace raytracer
