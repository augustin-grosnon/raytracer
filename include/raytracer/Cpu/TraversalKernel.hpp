#ifndef RAYTRACER_CPU_TRAVERSALKERNEL_HPP
#define RAYTRACER_CPU_TRAVERSALKERNEL_HPP

#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <cstddef>
#include <cstdint>

#ifdef __x86_64__
#include <immintrin.h>
#endif

namespace raytracer
{

// ! compiled once per instruction set. A shared inline function that is not inlined here may end up
// ! with AVX instructions in the baseline build.
template <typename InstructionSet> struct TraversalKernel
{
    using Lane [[gnu::vector_size(laneCount * sizeof(float))]] = float;
    using Mask [[gnu::vector_size(laneCount * sizeof(float))]] = std::int32_t;

    static constexpr auto stackSize = 384;

    struct Entry
    {
        std::uint32_t reference;
        float distance;
    };

    struct LaneVector
    {
        Lane x;
        Lane y;
        Lane z;
    };

    struct PreparedRay
    {
        LaneVector origin;
        LaneVector direction;
        LaneVector inverse;
        LaneVector scaledOrigin;
        std::size_t nearX;
        std::size_t nearY;
        std::size_t nearZ;
    };

    [[gnu::always_inline]] static auto spread(
        float value
    ) -> Lane
    {
        return Lane{} + value;
    }

    [[gnu::always_inline]] static auto load(
        const FacetPack::Lanes& values
    ) -> Lane
    {
        return *reinterpret_cast<const Lane*>(&values);
    }

    [[gnu::always_inline]] static auto smaller(
        Lane a, Lane b
    ) -> Lane
    {
        return a < b ? a : b;
    }

    [[gnu::always_inline]] static auto larger(
        Lane a, Lane b
    ) -> Lane
    {
        return a > b ? a : b;
    }

    [[gnu::always_inline]] static auto bits(
        Mask mask
    ) -> unsigned
    {
#ifdef __AVX__
        return static_cast<unsigned>(_mm256_movemask_ps(reinterpret_cast<__m256>(mask)));
#elifdef __SSE2__
        const auto* const halves = reinterpret_cast<const __m128*>(&mask);
        return static_cast<unsigned>(_mm_movemask_ps(halves[0])) |
               (static_cast<unsigned>(_mm_movemask_ps(halves[1])) << 4U);
#else
        auto result = 0U;

        for (auto lane = 0U; lane < laneCount; ++lane)
        {
            result |= (mask[lane] != 0 ? 1U : 0U) << lane;
        }

        return result;
#endif
    }

    [[gnu::always_inline]] static auto lowestBit(
        unsigned mask
    ) -> unsigned
    {
        return static_cast<unsigned>(__builtin_ctz(mask));
    }

    [[gnu::always_inline]] static auto product(
        const LaneVector& a, const LaneVector& b
    ) -> LaneVector
    {
        return {(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x)};
    }

    [[gnu::always_inline]] static auto inner(
        const LaneVector& a, const LaneVector& b
    ) -> Lane
    {
        return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
    }

    [[gnu::always_inline]] static auto prepare(
        const Ray& ray
    ) -> PreparedRay
    {
        const auto invert = [](float value) -> float {
            constexpr auto tiny = 1e-18F;
            const auto closest = value < 0 ? -tiny : tiny;
            return 1 / (value < tiny && value > -tiny ? closest : value);
        };

        const auto x = invert(ray.direction.x);
        const auto y = invert(ray.direction.y);
        const auto z = invert(ray.direction.z);

        return {
            .origin = {spread(ray.origin.x), spread(ray.origin.y), spread(ray.origin.z)},
            .direction =
                {spread(ray.direction.x), spread(ray.direction.y), spread(ray.direction.z)},
            .inverse = {spread(x), spread(y), spread(z)},
            .scaledOrigin =
                {spread(ray.origin.x * x), spread(ray.origin.y * y), spread(ray.origin.z * z)},
            .nearX = x < 0 ? 1U : 0U,
            .nearY = y < 0 ? 3U : 2U,
            .nearZ = z < 0 ? 5U : 4U,
        };
    }

    [[gnu::always_inline]] static auto hitChildren(
        const WideNode<laneCount>& node, const PreparedRay& ray, float farthest, Lane& distances
    ) -> unsigned
    {
        const auto toPlane = [&](std::size_t plane, Lane inverse, Lane scaledOrigin) -> Lane {
            return (load(node.bounds[plane]) * inverse) - scaledOrigin;
        };

        const auto enterX = toPlane(ray.nearX, ray.inverse.x, ray.scaledOrigin.x);
        const auto enterY = toPlane(ray.nearY, ray.inverse.y, ray.scaledOrigin.y);
        const auto enterZ = toPlane(ray.nearZ, ray.inverse.z, ray.scaledOrigin.z);
        const auto exitX = toPlane(ray.nearX ^ 1U, ray.inverse.x, ray.scaledOrigin.x);
        const auto exitY = toPlane(ray.nearY ^ 1U, ray.inverse.y, ray.scaledOrigin.y);
        const auto exitZ = toPlane(ray.nearZ ^ 1U, ray.inverse.z, ray.scaledOrigin.z);

        constexpr auto margin = 1.0000008F;
        const auto enter = larger(larger(enterX, enterY), larger(enterZ, Lane{}));
        const auto exit = smaller(smaller(exitX, exitY), smaller(exitZ, spread(farthest)));

        distances = enter;
        return bits(enter <= exit * margin);
    }

    [[gnu::always_inline]] static auto hitFacets(
        const FacetPack& pack,
        const PreparedRay& ray,
        float farthest,
        Lane& distances,
        Lane& us,
        Lane& vs
    ) -> unsigned
    {
        const LaneVector edge1{load(pack.edge1[0]), load(pack.edge1[1]), load(pack.edge1[2])};
        const LaneVector edge2{load(pack.edge2[0]), load(pack.edge2[1]), load(pack.edge2[2])};
        const LaneVector toOrigin{
            ray.origin.x - load(pack.origin[0]),
            ray.origin.y - load(pack.origin[1]),
            ray.origin.z - load(pack.origin[2]),
        };

        const auto p = product(ray.direction, edge2);
        const auto scale = 1 / inner(edge1, p);
        const auto q = product(toOrigin, edge1);

        us = inner(toOrigin, p) * scale;
        vs = inner(ray.direction, q) * scale;
        distances = inner(edge2, q) * scale;

        const auto isQuad = *reinterpret_cast<const Mask*>(&pack.quadMask);
        const auto limit = isQuad ? larger(us, vs) : us + vs;

        return bits(
            (us >= 0) & (vs >= 0) & (limit <= 1) & (distances > 0) & (distances < farthest)
        );
    }

    static auto closest(
        const CpuBvh& bvh, const Ray& ray
    ) -> Hit
    {
        Hit best;
        const auto* const shapes = bvh.shapes.data();
        const auto* const shapeOrder = bvh.shapeOrder.data();
        const auto* const packs = bvh.packs.data();
        const auto* const nodes = bvh.nodes.data();

        const auto tryShape = [&] [[gnu::always_inline]] (std::uint32_t index) -> void {
            const auto distance = intersectShape(shapes[index], ray, best.distance);

            if (distance < best.distance)
            {
                best.distance = distance;
                best.primitive = index;
                best.isShape = true;
            }
        };

        for (const auto *index = bvh.endlessShapes.data(), *end = index + bvh.endlessShapes.size();
             index != end;
             ++index)
        {
            tryShape(*index);
        }

        if (bvh.nodes.empty())
        {
            return best;
        }

        const auto prepared = prepare(ray);
        Entry stack[stackSize]; // NOLINT(cppcoreguidelines-pro-type-member-init)
        auto depth = 0;
        auto reference = 0U;

        while (true)
        {
            if (ChildReference::isLeaf(reference))
            {
                const auto first = ChildReference::index(reference);

                if (ChildReference::isShape(reference))
                {
                    for (auto offset = 0U; offset < ChildReference::count(reference); ++offset)
                    {
                        tryShape(shapeOrder[first + offset]);
                    }
                }
                else
                {
                    const auto& pack = packs[first];
                    Lane distances;
                    Lane us;
                    Lane vs;
                    auto hits = hitFacets(pack, prepared, best.distance, distances, us, vs);

                    for (; hits != 0; hits &= hits - 1)
                    {
                        const auto lane = lowestBit(hits);

                        if (distances[lane] < best.distance)
                        {
                            best.distance = distances[lane];
                            best.position.x = us[lane];
                            best.position.y = vs[lane];
                            best.primitive = pack.facets[lane];
                            best.isShape = false;
                        }
                    }
                }
            }
            else
            {
                const auto& node = nodes[reference];
                Lane distances;
                auto hits = hitChildren(node, prepared, best.distance, distances);

                if (hits != 0)
                {
                    const auto base = depth;

                    for (; hits != 0; hits &= hits - 1)
                    {
                        const auto lane = lowestBit(hits);
                        const Entry entry{
                            .reference = node.children[lane], .distance = distances[lane]};
                        auto slot = depth++;

                        for (; slot > base && stack[slot - 1].distance < entry.distance; --slot)
                        {
                            stack[slot] = stack[slot - 1];
                        }

                        stack[slot] = entry;
                    }
                }
            }

            do
            {
                if (depth == 0)
                {
                    return best;
                }

                --depth;
                // cppcheck-suppress uninitvar
            } while (stack[depth].distance > best.distance);

            reference = stack[depth].reference;
        }
    }

    static auto isOccluded(
        const CpuBvh& bvh, const Ray& ray, float farthest
    ) -> bool
    {
        const auto* const shapes = bvh.shapes.data();
        const auto* const shapeOrder = bvh.shapeOrder.data();
        const auto* const packs = bvh.packs.data();
        const auto* const nodes = bvh.nodes.data();
        const auto isBlocked = [&] [[gnu::always_inline]] (std::uint32_t index) -> bool {
            return intersectShape(shapes[index], ray, farthest) < farthest;
        };

        for (const auto *index = bvh.endlessShapes.data(), *end = index + bvh.endlessShapes.size();
             index != end;
             ++index)
        {
            if (isBlocked(*index))
            {
                return true;
            }
        }

        if (bvh.nodes.empty())
        {
            return false;
        }

        const auto prepared = prepare(ray);
        std::uint32_t stack[stackSize]; // NOLINT(cppcoreguidelines-pro-type-member-init)
        auto depth = 1;
        stack[0] = 0;

        while (depth > 0)
        {
            const auto reference = stack[--depth];
            Lane distances;

            if (!ChildReference::isLeaf(reference))
            {
                const auto& node = nodes[reference];
                auto hits = hitChildren(node, prepared, farthest, distances);

                for (; hits != 0; hits &= hits - 1)
                {
                    stack[depth++] = node.children[lowestBit(hits)];
                }

                continue;
            }

            const auto first = ChildReference::index(reference);

            if (!ChildReference::isShape(reference))
            {
                Lane us;
                Lane vs;

                if (hitFacets(packs[first], prepared, farthest, distances, us, vs) != 0)
                {
                    return true;
                }

                continue;
            }

            for (auto offset = 0U; offset < ChildReference::count(reference); ++offset)
            {
                if (isBlocked(shapeOrder[first + offset]))
                {
                    return true;
                }
            }
        }

        return false;
    }
};

} // namespace raytracer

#endif // RAYTRACER_CPU_TRAVERSALKERNEL_HPP
