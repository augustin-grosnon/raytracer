#ifndef RAYTRACER_ACCEL_BINARYBVH_HPP
#define RAYTRACER_ACCEL_BINARYBVH_HPP

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <vector>

namespace raytracer
{

struct BinaryNode
{
    Bounds bounds;
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    std::uint32_t left = 0;
    bool isShapeLeaf = false;

    [[nodiscard]] auto isLeaf() const -> bool
    {
        return count > 0;
    }
};

struct BinaryBvh
{
    std::vector<BinaryNode> nodes;
    std::vector<std::uint32_t> primitives;

    [[nodiscard]] static auto build(const Scene& scene, std::uint32_t largestLeaf) -> BinaryBvh;
};

} // namespace raytracer

#endif // RAYTRACER_ACCEL_BINARYBVH_HPP
