#include "Boxes.hpp"
#include "Figures.hpp"
#include "Paths.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <print>
#include <span>
#include <stdexcept>
#include <utility>

namespace
{

auto load(
    const std::filesystem::path& path
) -> raytracer::Scene
{
    auto loaded = raytracer::loadScene(path);

    if (!loaded)
    {
        throw std::runtime_error(loaded.error().message);
    }

    return std::move(loaded->scene);
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        const std::span arguments(argv, static_cast<std::size_t>(argc));

        if (arguments.size() != 4)
        {
            std::println(stderr, "Usage: raytracer_walkthrough <scene.cfg> <mesh.cfg> <folder>");
            return EXIT_FAILURE;
        }

        const auto scene = load(arguments[1]);

        std::println(
            R"({{"paths":{},"boxes":{},"figures":{}}})",
            walkthrough::pathsOf(scene),
            walkthrough::boxesOf(load(arguments[2])),
            walkthrough::drawFigures(scene, arguments[3])
        );
        return EXIT_SUCCESS;
    }
    catch (const std::exception& error)
    {
        std::fputs(error.what(), stderr);
        return EXIT_FAILURE;
    }
}
