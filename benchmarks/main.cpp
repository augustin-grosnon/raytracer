#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <print>
#include <utility>
#include <vector>

namespace
{

using Clock = std::chrono::steady_clock;

constexpr auto size = raytracer::Extent{.width = 512, .height = 512};
constexpr auto warmup = std::chrono::milliseconds(300);
constexpr auto duration = std::chrono::milliseconds(1500);

auto megapathsPerSecond(
    raytracer::LoadedScene loaded, raytracer::DeviceKind kind
) -> double
{
    auto settings = loaded.scene.settings;
    const auto camera = loaded.scene.camera;
    settings.samples = std::numeric_limits<int>::max();
    settings.noiseThreshold = 0;

    const auto device = raytracer::createDevice(
        std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(std::move(loaded.scene))
        ),
        {.kind = kind}
    );

    if (!device)
    {
        return 0;
    }

    raytracer::Renderer renderer(**device, settings);
    renderer.start(camera, size);

    for (const auto end = Clock::now() + warmup; Clock::now() < end;)
    {
        renderer.advance(warmup / 4);
    }

    const auto first = renderer.samples();
    const auto begin = Clock::now();

    while (Clock::now() - begin < duration)
    {
        renderer.advance(duration / 5);
    }

    const std::chrono::duration<double> elapsed = Clock::now() - begin;
    const auto paths = static_cast<double>(size.area()) * (renderer.samples() - first);
    return paths / elapsed.count() / 1e6;
}

auto run(
    std::vector<std::filesystem::path> scenes
) -> int
{
    if (scenes.empty())
    {
        scenes = {
            "scenes/shapes/cone-cornell.cfg",
            "scenes/gallery/nine-spheres.cfg",
            "scenes/materials/refraction.cfg",
            "scenes/materials/bricks-relief.cfg",
            "scenes/meshes/menger.cfg",
            "scenes/meshes/teapot.cfg",
            "scenes/gallery/mask.cfg",
        };
    }

    std::println("{:<24}{:>12}{:>12}{:>10}", "Mpaths/s", "CPU", "GPU", "GPU/CPU");

    for (const auto& path : scenes)
    {
        std::array<double, 2> speeds{};

        for (const auto kind : {raytracer::DeviceKind::Cpu, raytracer::DeviceKind::Gpu})
        {
            auto loaded = raytracer::loadScene(path);

            if (!loaded)
            {
                std::println(stderr, "{}", loaded.error().message);
                return EXIT_FAILURE;
            }

            speeds.at(kind == raytracer::DeviceKind::Gpu ? 1 : 0) =
                megapathsPerSecond(*std::move(loaded), kind);
        }

        std::println(
            "{:<24}{:>12.2f}{:>12.2f}{:>10.1f}",
            path.stem().string(),
            speeds[0],
            speeds[1],
            speeds[1] / speeds[0]
        );
    }

    return EXIT_SUCCESS;
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        return run({argv + 1, argv + argc});
    }
    catch (const std::exception& error)
    {
        std::fputs(error.what(), stderr);
        return EXIT_FAILURE;
    }
}
