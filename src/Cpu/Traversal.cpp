#include "raytracer/Cpu/Traversal.hpp"

#include "raytracer/Accel/BinaryBvh.hpp"
#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace raytracer
{

auto CpuBvh::from(
    const Scene& scene
) -> CpuBvh
{
    auto wide = WideBvh<laneCount>::from(BinaryBvh::build(scene, laneCount));

    CpuBvh result{
        .nodes = std::move(wide.nodes),
        .packs = {},
        .shapeOrder = std::move(wide.primitives),
        .shapes = scene.shapes,
        .endlessShapes = {},
    };

    for (auto index = std::uint32_t{0}; index < scene.shapes.size(); ++index)
    {
        if (!scene.shapes[index].isBounded())
        {
            result.endlessShapes.push_back(index);
        }
    }

    for (auto& node : result.nodes)
    {
        for (auto& child : node.children)
        {
            if (!ChildReference::isLeaf(child) || ChildReference::isShape(child))
            {
                continue;
            }

            const auto first = ChildReference::index(child);
            const auto count = ChildReference::count(child);
            FacetPack pack{};

            for (auto lane = 0U; lane < count; ++lane)
            {
                const auto index = result.shapeOrder[first + lane];
                const auto& facet = scene.facets[index];

                for (auto axis = std::size_t{0}; axis < 3; ++axis)
                {
                    pack.origin[axis][lane] = facet.origin[axis];
                    pack.edge1[axis][lane] = facet.edge1[axis];
                    pack.edge2[axis][lane] = facet.edge2[axis];
                }

                pack.quadMask[lane] = facet.kind == FacetKind::Quad ? -1 : 0;
                pack.facets[lane] = index;
            }

            child =
                ChildReference::leaf(static_cast<std::uint32_t>(result.packs.size()), count, false);
            result.packs.push_back(pack);
        }
    }

    return result;
}

auto supportedTraversals() -> std::vector<Traversal>
{
    std::vector<Traversal> result;

#ifdef __x86_64__
    if (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512vl") &&
        __builtin_cpu_supports("avx512dq"))
    {
        result.push_back(avx512Traversal);
    }

    if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma"))
    {
        result.push_back(avx2Traversal);
    }
#endif

    result.push_back(baselineTraversal);
    return result;
}

} // namespace raytracer
