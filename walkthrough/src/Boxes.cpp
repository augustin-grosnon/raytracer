#include "Boxes.hpp"

#include "raytracer/Accel/BinaryBvh.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <format>
#include <string>

namespace walkthrough
{

namespace
{

using raytracer::BinaryBvh;
using raytracer::Vec3;

constexpr auto deepestLevel = 10;
constexpr auto largestLeaf = 8U;

auto toJson(
    const Vec3& value
) -> std::string
{
    return std::format("[{:.6g},{:.6g},{:.6g}]", value.x, value.y, value.z);
}

// NOLINTNEXTLINE(misc-no-recursion)
auto countTriangles(
    const BinaryBvh& bvh, std::uint32_t index
) -> std::uint32_t
{
    const auto& node = bvh.nodes[index];

    return node.isLeaf() ? node.count
                         : countTriangles(bvh, node.left) + countTriangles(bvh, node.left + 1);
}

// NOLINTNEXTLINE(misc-no-recursion)
auto addBoxes(
    std::string& json, const BinaryBvh& bvh, std::uint32_t index, int level
) -> void
{
    const auto& [lower, upper] = bvh.nodes[index].bounds;
    const auto isLast = bvh.nodes[index].isLeaf() || level == deepestLevel;

    json += std::format(
        "{}[{},{},{},{:.3g},{:.3g},{:.3g},{:.3g},{:.3g},{:.3g}]",
        json.empty() ? "" : ",",
        level,
        static_cast<int>(isLast),
        countTriangles(bvh, index),
        lower.x,
        lower.y,
        lower.z,
        upper.x,
        upper.y,
        upper.z
    );

    if (!isLast)
    {
        addBoxes(json, bvh, bvh.nodes[index].left, level + 1);
        addBoxes(json, bvh, bvh.nodes[index].left + 1, level + 1);
    }
}

} // namespace

auto boxesOf(
    const raytracer::Scene& scene
) -> std::string
{
    const auto bvh = BinaryBvh::build(scene, largestLeaf);
    const auto size = scene.settings.size;
    const auto camera = raytracer::CameraRays::from(scene.camera, size);
    std::string boxes;
    addBoxes(boxes, bvh, 0, 0);

    return std::format(
        R"({{"width":{},"height":{},"levels":{},"origin":{},"corner":{},"stepX":{},"stepY":{},"boxes":[{}]}})",
        size.width,
        size.height,
        deepestLevel + 1,
        toJson(camera.origin),
        toJson(camera.corner),
        toJson(camera.stepX),
        toJson(camera.stepY),
        boxes
    );
}

} // namespace walkthrough
