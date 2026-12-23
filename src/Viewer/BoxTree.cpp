#include "raytracer/Viewer/BoxTree.hpp"

#include "raytracer/Accel/BinaryBvh.hpp"
#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

auto isCrossed(
    const Bounds& bounds, const Ray& ray, float farthest
) -> bool
{
    auto enter = 0.0F;
    auto leave = farthest;

    for (auto axis = std::size_t{0}; axis < 3; ++axis)
    {
        const auto lower = (bounds.lower[axis] - ray.origin[axis]) / ray.direction[axis];
        const auto upper = (bounds.upper[axis] - ray.origin[axis]) / ray.direction[axis];
        enter = std::max(enter, std::min(lower, upper));
        leave = std::min(leave, std::max(lower, upper));
    }

    return enter <= leave;
}

} // namespace

BoxTree::BoxTree(
    const Scene& scene
)
    : tree_(WideBvh<laneCount>::from(BinaryBvh::build(scene, laneCount)))
    , counts_(tree_.nodes.size())
{
    if (!tree_.nodes.empty())
    {
        countBelow(0);
    }
}

auto BoxTree::total() const -> std::size_t
{
    return counts_.empty() ? 0 : counts_.front();
}

auto BoxTree::boundsOf(
    std::size_t node, std::size_t slot
) const -> Bounds
{
    const auto& bounds = tree_.nodes[node].bounds;
    return {
        .lower = {bounds[0][slot], bounds[2][slot], bounds[4][slot]},
        .upper = {bounds[1][slot], bounds[3][slot], bounds[5][slot]},
    };
}

auto BoxTree::countBelow(
    std::size_t node
) -> std::size_t
{
    auto count = std::size_t{0};

    for (auto slot = std::size_t{0}; slot < laneCount; ++slot)
    {
        if (!boundsOf(node, slot).isEmpty())
        {
            const auto child = tree_.nodes[node].children[slot];
            count += ChildReference::isLeaf(child) ? ChildReference::count(child)
                                                   : countBelow(ChildReference::index(child));
        }
    }

    counts_[node] = count;
    return count;
}

auto BoxTree::levelsAlong(
    const Ray& ray, float farthest
) const -> std::vector<BoxLevel>
{
    if (total() == 0)
    {
        return {};
    }

    Bounds whole;

    for (auto slot = std::size_t{0}; slot < laneCount; ++slot)
    {
        whole.grow(boundsOf(0, slot));
    }

    std::vector<BoxLevel> levels{
        {.crossed = {whole}, .skipped = {}, .tested = 1, .entered = 1, .left = total()}};
    std::vector<std::size_t> open{0};
    std::vector<Bounds> lastBoxes;
    auto inLastBoxes = std::size_t{0};

    while (!open.empty())
    {
        BoxLevel level;
        std::vector<std::size_t> next;

        for (const auto node : open)
        {
            for (auto slot = std::size_t{0}; slot < laneCount; ++slot)
            {
                const auto bounds = boundsOf(node, slot);

                if (bounds.isEmpty())
                {
                    continue;
                }

                ++level.tested;

                if (!isCrossed(bounds, ray, farthest))
                {
                    level.skipped.push_back(bounds);
                    continue;
                }

                ++level.entered;
                const auto child = tree_.nodes[node].children[slot];

                if (ChildReference::isLeaf(child))
                {
                    lastBoxes.push_back(bounds);
                    inLastBoxes += ChildReference::count(child);
                }
                else
                {
                    const auto index = std::size_t{ChildReference::index(child)};
                    level.crossed.push_back(bounds);
                    level.left += counts_[index];
                    next.push_back(index);
                }
            }
        }

        level.crossed.append_range(lastBoxes);
        level.left += inLastBoxes;
        levels.push_back(std::move(level));
        open = std::move(next);
    }

    return levels;
}

} // namespace raytracer
