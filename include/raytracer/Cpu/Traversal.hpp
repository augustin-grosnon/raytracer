#ifndef RAYTRACER_CPU_TRAVERSAL_HPP
#define RAYTRACER_CPU_TRAVERSAL_HPP

#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace raytracer
{

inline constexpr auto laneCount = std::size_t{8};

struct alignas(
    laneCount * sizeof(float)
) FacetPack
{
    using Lanes = std::array<float, laneCount>;

    std::array<Lanes, 3> origin;
    std::array<Lanes, 3> edge1;
    std::array<Lanes, 3> edge2;
    std::array<std::int32_t, laneCount> quadMask;
    std::array<std::uint32_t, laneCount> facets;
};

struct Hit
{
    float distance = std::numeric_limits<float>::infinity();
    Vec2 position;
    std::uint32_t primitive = 0;
    bool isShape = false;

    [[nodiscard]] auto isMiss() const -> bool
    {
        return distance == std::numeric_limits<float>::infinity();
    }
};

struct CpuBvh
{
    std::vector<WideNode<laneCount>> nodes;
    std::vector<FacetPack> packs;
    std::vector<std::uint32_t> shapeOrder;
    std::vector<Shape> shapes;
    std::vector<std::uint32_t> endlessShapes;

    [[nodiscard]] static auto from(const Scene& scene) -> CpuBvh;
};

struct Traversal
{
    const char* name;
    auto (*closest)(const CpuBvh& bvh, const Ray& ray) -> Hit;
    auto (*isOccluded)(const CpuBvh& bvh, const Ray& ray, float farthest) -> bool;
};

extern const Traversal baselineTraversal;

#ifdef __x86_64__
extern const Traversal avx2Traversal;
extern const Traversal avx512Traversal;
#endif

[[nodiscard]] auto supportedTraversals() -> std::vector<Traversal>;

} // namespace raytracer

#endif // RAYTRACER_CPU_TRAVERSAL_HPP
