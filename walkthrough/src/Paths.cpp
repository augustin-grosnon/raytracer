#include "Paths.hpp"

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace walkthrough
{

namespace
{

using raytracer::CameraRays;
using raytracer::Extent;
using raytracer::MaterialKind;
using raytracer::PathEvent;
using raytracer::PathVertex;
using raytracer::Vec3;

constexpr Extent grid{.width = 32, .height = 18};
constexpr auto pathsPerCell = 3U;

auto nameOf(
    PathEvent event
) -> std::string_view
{
    switch (event)
    {
    case PathEvent::Escape:
        return "escape";
    case PathEvent::Light:
        return "light";
    case PathEvent::Scatter:
        return "scatter";
    case PathEvent::Specular:
        return "specular";
    case PathEvent::Volume:
        return "volume";
    }

    std::unreachable();
}

auto nameOf(
    MaterialKind material
) -> std::string_view
{
    switch (material)
    {
    case MaterialKind::Diffuse:
        return "diffuse";
    case MaterialKind::Metal:
        return "metal";
    case MaterialKind::Glass:
        return "glass";
    case MaterialKind::Plastic:
        return "plastic";
    case MaterialKind::Light:
        return "light";
    case MaterialKind::Boundary:
        return "boundary";
    }

    std::unreachable();
}

auto toJson(
    const Vec3& value
) -> std::string
{
    return std::format("{:.3g},{:.3g},{:.3g}", value.x, value.y, value.z);
}

auto positionOnImage(
    const CameraRays& camera, Extent size, const Vec3& point
) -> std::string
{
    const auto forward = cross(camera.stepX, camera.stepY);
    const auto toPoint = point - camera.origin;
    const auto depth = dot(toPoint, forward) / dot(camera.corner, forward);

    if (depth <= 0)
    {
        return "null,null";
    }

    const auto onPlane = (toPoint * (1 / depth)) - camera.corner;
    const auto x = dot(onPlane, camera.stepX) / dot(camera.stepX, camera.stepX);
    const auto y = dot(onPlane, camera.stepY) / dot(camera.stepY, camera.stepY);
    return std::format(
        "{:.3f},{:.3f}", x / static_cast<float>(size.width), y / static_cast<float>(size.height)
    );
}

} // namespace

auto pathsOf(
    const raytracer::Scene& scene
) -> std::string
{
    auto prepared = raytracer::PreparedScene::from(scene);
    // * without targets, camera paths count all their light instead of leaving some to lamp paths.
    prepared.causticTargets.clear();
    const auto size = scene.settings.size;
    const auto camera = CameraRays::from(scene.camera, size);
    const auto media = prepared.mediaAround(scene.camera.position);
    const raytracer::PathTracer tracer(prepared, raytracer::supportedTraversals().front());
    std::string pixels;

    const auto trace = [&](int x, int y, std::uint32_t sample) -> std::string {
        raytracer::Sampler sampler(static_cast<std::uint32_t>((y * size.width) + x), sample);
        const auto jitter = sampler.next2D();
        const auto lens = sampler.next2D();
        const auto ray = camera.through(
            {.x = static_cast<float>(x) + jitter.x, .y = static_cast<float>(y) + jitter.y}, lens
        );
        std::string steps;

        static_cast<void>(tracer.trace(ray, media, sampler, [&](const PathVertex& vertex) -> void {
            steps += std::format(
                R"({}["{}","{}",{},{},{}])",
                steps.empty() ? "" : ",",
                nameOf(vertex.event),
                nameOf(vertex.material),
                positionOnImage(camera, size, vertex.point),
                toJson(vertex.throughput),
                toJson(vertex.added)
            );
        }));

        return steps;
    };

    for (auto cell = 0; cell < grid.width * grid.height; ++cell)
    {
        const auto x = ((2 * (cell % grid.width)) + 1) * size.width / (2 * grid.width);
        const auto y = ((2 * (cell / grid.width)) + 1) * size.height / (2 * grid.height);
        pixels += cell == 0 ? "[" : ",[";

        for (auto sample = 0U; sample < pathsPerCell; ++sample)
        {
            pixels += std::format("{}[{}]", sample == 0 ? "" : ",", trace(x, y, sample));
        }

        pixels += "]";
    }

    return std::format(
        R"({{"columns":{},"rows":{},"samples":{},"pixels":[{}]}})",
        grid.width,
        grid.height,
        scene.settings.samples,
        pixels
    );
}

} // namespace walkthrough
