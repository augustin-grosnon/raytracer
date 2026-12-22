#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <format>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace
{

using raytracer::CameraRays;
using raytracer::Extent;
using raytracer::MaterialKind;
using raytracer::PathEvent;
using raytracer::PathVertex;
using raytracer::Vec3;

constexpr auto cellsPerSide = 16;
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
    return std::format("[{:.4g},{:.4g},{:.4g}]", value.x, value.y, value.z);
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
        return "null";
    }

    const auto onPlane = (toPoint * (1 / depth)) - camera.corner;
    const auto x = dot(onPlane, camera.stepX) / dot(camera.stepX, camera.stepX);
    const auto y = dot(onPlane, camera.stepY) / dot(camera.stepY, camera.stepY);
    return std::format(
        "[{:.4f},{:.4f}]", x / static_cast<float>(size.width), y / static_cast<float>(size.height)
    );
}

auto run(
    std::span<char*> arguments
) -> int
{
    if (arguments.size() != 2)
    {
        std::println(stderr, "Usage: raytracer_walkthrough <scene.cfg>");
        return EXIT_FAILURE;
    }

    auto loaded = raytracer::loadScene(arguments[1]);

    if (!loaded)
    {
        std::println(stderr, "{}", loaded.error().message);
        return EXIT_FAILURE;
    }

    const auto prepared = raytracer::PreparedScene::from(std::move(loaded->scene));
    const auto& settings = prepared.scene.settings;
    const auto size = settings.size;
    const auto camera = CameraRays::from(prepared.scene.camera, size);
    const auto media = prepared.mediaAround(prepared.scene.camera.position);
    const raytracer::PathTracer tracer(prepared, raytracer::supportedTraversals().front());

    std::print(
        R"({{"width":{},"height":{},"samples":{},"grid":{},"pixels":[)",
        size.width,
        size.height,
        settings.samples,
        cellsPerSide
    );

    for (auto cell = 0; cell < cellsPerSide * cellsPerSide; ++cell)
    {
        const auto x = ((2 * (cell % cellsPerSide)) + 1) * size.width / (2 * cellsPerSide);
        const auto y = ((2 * (cell / cellsPerSide)) + 1) * size.height / (2 * cellsPerSide);
        const auto pixel = static_cast<std::uint32_t>((y * size.width) + x);
        std::print("{}[", cell == 0 ? "" : ",");

        for (auto sample = 0U; sample < pathsPerCell; ++sample)
        {
            raytracer::Sampler sampler(pixel, sample);
            const auto jitter = sampler.next2D();
            const auto lens = sampler.next2D();
            const auto ray = camera.through(
                {.x = static_cast<float>(x) + jitter.x, .y = static_cast<float>(y) + jitter.y}, lens
            );
            std::string vertices;

            const auto observe = [&](const PathVertex& vertex) -> void {
                vertices += std::format(
                    R"({}{{"event":"{}","material":"{}","at":{},"carried":{},"added":{}}})",
                    vertices.empty() ? "" : ",",
                    nameOf(vertex.event),
                    nameOf(vertex.material),
                    positionOnImage(camera, size, vertex.point),
                    toJson(vertex.throughput),
                    toJson(vertex.added)
                );
            };

            const auto path = tracer.trace(ray, media, sampler, observe);
            std::print(
                R"({}{{"color":{},"steps":[{}]}})",
                sample == 0 ? "" : ",",
                toJson(path.radiance),
                vertices
            );
        }

        std::print("]");
    }

    std::println("]}}");
    return EXIT_SUCCESS;
}

} // namespace

auto main(
    int count, char** arguments
) -> int
{
    try
    {
        return run(std::span(arguments, static_cast<std::size_t>(count)));
    }
    catch (const std::exception& error)
    {
        std::fputs(error.what(), stderr);
        return EXIT_FAILURE;
    }
}
