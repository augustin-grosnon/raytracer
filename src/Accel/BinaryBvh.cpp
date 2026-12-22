#include "raytracer/Accel/BinaryBvh.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <future>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto binCount = 16;
constexpr auto traversalCost = 1.0F;
constexpr auto facetLeafCost = 1.0F;
constexpr auto shapeCost = 1.5F;
constexpr auto deepestSplit = 48;
constexpr auto parallelThreshold = std::size_t{16384};

struct Item
{
    Bounds bounds;
    Vec3 center;
    std::uint32_t primitive = 0;
    bool isShape = false;
};

struct Bin
{
    Bounds bounds;
    std::uint32_t facets = 0;
    std::uint32_t shapes = 0;

    auto add(
        const Bin& other
    ) -> void
    {
        bounds.grow(other.bounds);
        facets += other.facets;
        shapes += other.shapes;
    }
};

struct Split
{
    float cost = std::numeric_limits<float>::infinity();
    std::size_t axis = 0;
    int bin = 0;
};

struct Binning
{
    float lower;
    float scale;

    Binning(
        const Bounds& centers, std::size_t axis
    )
        : lower(centers.lower[axis])
        , scale(binCount / centers.extent()[axis])
    {
    }

    [[nodiscard]] auto operator()(
        float center
    ) const -> int
    {
        return std::clamp(static_cast<int>((center - lower) * scale), 0, binCount - 1);
    }
};

class Builder
{
public:

    Builder(
        std::vector<Item>& items, std::uint32_t largestLeaf
    )
        : items_(items)
        , nodes_(items.size() * 2)
        , largestLeaf_(largestLeaf)
    {
    }

    [[nodiscard]] auto build() -> std::vector<BinaryNode>
    {
        split(0, 0, items_.size(), 0);
        nodes_.resize(used_);
        return std::move(nodes_);
    }

private:

    [[nodiscard]] auto costOf(
        const Bin& bin
    ) const -> float
    {
        const auto packs = (bin.facets + largestLeaf_ - 1) / largestLeaf_;
        return bin.bounds.halfArea() * ((static_cast<float>(packs) * facetLeafCost) +
                                        (static_cast<float>(bin.shapes) * shapeCost));
    }

    [[nodiscard]] auto bestSplit(
        std::span<const Item> items, const Bounds& centers
    ) const -> Split
    {
        Split best;

        for (auto axis = std::size_t{0}; axis < 3; ++axis)
        {
            if (!(centers.extent()[axis] > 0))
            {
                continue;
            }

            const Binning binOf(centers, axis);
            std::array<Bin, binCount> bins{};

            for (const auto& item : items)
            {
                auto& bin = bins[static_cast<std::size_t>(binOf(item.center[axis]))];
                bin.bounds.grow(item.bounds);
                ++(item.isShape ? bin.shapes : bin.facets);
            }

            std::array<float, binCount> rightCosts{};
            Bin right;

            for (auto bin = std::size_t{binCount - 1}; bin > 0; --bin)
            {
                right.add(bins[bin]);
                rightCosts[bin] = costOf(right);
            }

            Bin left;

            for (auto bin = std::size_t{0}; bin + 1 < binCount; ++bin)
            {
                left.add(bins[bin]);

                if (const auto cost = costOf(left) + rightCosts[bin + 1]; cost < best.cost)
                {
                    best = {.cost = cost, .axis = axis, .bin = static_cast<int>(bin)};
                }
            }
        }

        return best;
    }

    auto split(
        std::uint32_t index, std::size_t first, std::size_t count, int depth
    ) -> void
    {
        const auto items = std::span(items_).subspan(first, count);
        auto& node = nodes_[index];
        Bounds centers;
        Bin all;

        for (const auto& item : items)
        {
            all.bounds.grow(item.bounds);
            centers.grow(item.center);
            ++(item.isShape ? all.shapes : all.facets);
        }

        node.bounds = all.bounds;

        const auto isUniform = all.shapes == 0 || all.facets == 0;
        const auto canBeLeaf = isUniform && count <= largestLeaf_;
        const auto best = bestSplit(items, centers);
        const auto area = all.bounds.halfArea();

        if (canBeLeaf && (count == 1 || costOf(all) <= best.cost + (traversalCost * area)))
        {
            node.first = static_cast<std::uint32_t>(first);
            node.count = static_cast<std::uint32_t>(count);
            node.isShapeLeaf = all.shapes > 0;
            return;
        }

        const auto middle = partition(items, centers, best, depth);
        const auto left = used_.fetch_add(2);
        node.left = left;

        const auto splitLeft = [this, left, first, middle, depth] -> void {
            split(left, first, middle, depth + 1);
        };

        if (count > parallelThreshold)
        {
            const auto pending = std::async(std::launch::async, splitLeft);
            split(left + 1, first + middle, count - middle, depth + 1);
            pending.wait();
            return;
        }

        splitLeft();
        split(left + 1, first + middle, count - middle, depth + 1);
    }

    static auto partition(
        std::span<Item> items, const Bounds& centers, const Split& best, int depth
    ) -> std::size_t
    {
        const auto sizeBefore = [&](const auto& tail) -> std::size_t {
            return items.size() - tail.size();
        };

        if (best.cost < std::numeric_limits<float>::infinity() && depth < deepestSplit)
        {
            const Binning binOf(centers, best.axis);
            const auto middle =
                sizeBefore(std::ranges::partition(items, [&](const Item& item) -> bool {
                    return binOf(item.center[best.axis]) <= best.bin;
                }));

            if (middle > 0 && middle < items.size())
            {
                return middle;
            }
        }

        const auto byKind = sizeBefore(std::ranges::partition(items, &Item::isShape));

        return byKind > 0 && byKind < items.size() ? byKind : items.size() / 2;
    }

    std::vector<Item>& items_;
    std::vector<BinaryNode> nodes_;
    std::atomic<std::uint32_t> used_ = 1;
    std::uint32_t largestLeaf_;
};

} // namespace

auto BinaryBvh::build(
    const Scene& scene, std::uint32_t largestLeaf
) -> BinaryBvh
{
    std::vector<Item> items;
    items.reserve(scene.facets.size() + scene.shapes.size());

    const auto add = [&](const Bounds& bounds, std::size_t primitive, bool isShape) -> void {
        items.push_back({
            .bounds = bounds,
            .center = bounds.center(),
            .primitive = static_cast<std::uint32_t>(primitive),
            .isShape = isShape,
        });
    };

    for (auto index = std::size_t{0}; index < scene.facets.size(); ++index)
    {
        add(scene.facets[index].bounds(), index, false);
    }

    for (auto index = std::size_t{0}; index < scene.shapes.size(); ++index)
    {
        if (scene.shapes[index].isBounded())
        {
            add(scene.shapes[index].bounds(), index, true);
        }
    }

    if (items.empty())
    {
        return {};
    }

    BinaryBvh result{.nodes = Builder(items, largestLeaf).build(), .primitives = {}};
    result.primitives.reserve(items.size());

    for (const auto& item : items)
    {
        result.primitives.push_back(item.primitive);
    }

    return result;
}

} // namespace raytracer
