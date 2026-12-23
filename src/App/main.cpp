#include "raytracer/App/Options.hpp"
#include "raytracer/Error.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#ifdef RAYTRACER_HAS_VIEWER
#include "raytracer/App/SceneList.hpp"
#include "raytracer/Viewer/Viewer.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>

namespace
{

constexpr std::string_view usage = R"(Usage: raytracer <scene.cfg> [options]
       raytracer <scene.cfg> --view
       raytracer <folder>

  -o, --output <file>   Image to write, .png, .jpg or .hdr (default: <scene>.png)
      --view            Open a window to explore and edit scenes, like for a folder
      --device <name>   auto, cpu or gpu (default: auto)
      --devices         List the devices
      --threads <n>     CPU threads (default: all)
      --samples <n>     Samples per pixel
      --width <n>       Image width, the height follows
      --noise <level>   Stop sampling areas once their noise is below this level, like 0.05, 0 for never
      --denoise         Smooth the remaining noise

Window controls
  1 to 7                Open or close a page of the panel
  Tab                   Hide the panel
  Left, Right           Previous, next scene, or step of a path
  W A S D               Move, with Shift 4 times faster
  Space, C              Up, down
  Mouse drag            Look around
  Right drag            Turn around the target
  Mouse wheel           Closer, farther
  R                     Back to the first view
  P                     Save the image
  Ctrl Z, Ctrl Shift Z  Undo, redo
  Ctrl D, Delete        Duplicate, delete the selected object
  Escape                Close

The Controls page of the window shows and changes the keys. W A S D is a place
on the keyboard, so other layouts have other letters there.
)";

auto applyOverrides(
    const raytracer::Options& options, raytracer::RenderSettings& settings
) -> void
{
    settings.samples = options.samples.value_or(settings.samples);
    settings.noiseThreshold = options.noiseThreshold.value_or(settings.noiseThreshold);
    settings.denoise |= options.denoise;

    if (options.width)
    {
        const auto ratio =
            static_cast<double>(settings.size.height) / static_cast<double>(settings.size.width);
        settings.size = {
            .width = *options.width,
            .height = std::max(1, static_cast<int>(std::lround(*options.width * ratio))),
        };
    }
}

auto showProgress(
    double progress
) -> void
{
    constexpr auto width = 40;
    const auto filled = static_cast<int>(progress * width);

    std::print(
        stderr,
        "\r[{}{}] {:3.0f}%",
        std::string(static_cast<std::size_t>(filled), '='),
        std::string(static_cast<std::size_t>(width - filled), ' '),
        progress * 100
    );
}

auto renderToFile(
    const raytracer::Options& options, raytracer::LoadedScene loaded
) -> raytracer::Result<void>
{
    using Clock = std::chrono::steady_clock;

    const auto settings = loaded.scene.settings;
    const auto camera = loaded.scene.camera;
    const auto output = options.outputOf(options.scene);
    auto device = raytracer::createDevice(
        std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(std::move(loaded.scene))
        ),
        options.device
    );

    if (!device)
    {
        return std::unexpected(device.error());
    }

    const auto begin = Clock::now();
    const auto isInteractive = isatty(STDERR_FILENO) == 1;
    raytracer::Renderer renderer(**device, settings);
    renderer.start(camera, settings.size);

    while (!renderer.isDone())
    {
        renderer.advance(std::chrono::milliseconds(200));

        if (isInteractive)
        {
            showProgress(renderer.progress());
        }
    }

    const auto image = renderer.image();
    const std::chrono::duration<double> elapsed = Clock::now() - begin;

    if (const auto saved = raytracer::saveImage(image, settings.display, output); !saved)
    {
        return saved;
    }

    std::println(
        stderr,
        "{}{} | {}x{} | {} samples | {:.2f} s | {}",
        isInteractive ? "\r\x1b[K" : "",
        output.string(),
        settings.size.width,
        settings.size.height,
        renderer.samples(),
        elapsed.count(),
        (*device)->name()
    );

    return {};
}

auto run(
    const raytracer::Options& options
) -> raytracer::Result<void>
{
    if (options.view || std::filesystem::is_directory(options.scene))
    {
#ifdef RAYTRACER_HAS_VIEWER
        auto scenes = raytracer::SceneList::around(options.scene);

        if (!scenes)
        {
            return std::unexpected(scenes.error());
        }

        return raytracer::view({
            .scenes = *std::move(scenes),
            .device = options.device,
            .applyOverrides = std::bind_front(applyOverrides, options),
            .outputOf = std::bind_front(&raytracer::Options::outputOf, options),
        });
#else
        return std::unexpected(raytracer::Error{"This build has no viewer"});
#endif
    }

    auto loaded = raytracer::loadScene(options.scene);

    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }

    applyOverrides(options, loaded->scene.settings);
    return renderToFile(options, *std::move(loaded));
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        const auto options = raytracer::Options::parse({argv, static_cast<std::size_t>(argc)});

        if (!options)
        {
            std::println(stderr, "{}", options.error().message);
            return EXIT_FAILURE;
        }

        if (options->help)
        {
            std::print("{}", usage);
            return EXIT_SUCCESS;
        }

        if (options->listDevices)
        {
            for (const auto& name : raytracer::deviceNames())
            {
                std::println("{}", name);
            }

            return EXIT_SUCCESS;
        }

        if (const auto result = run(*options); !result)
        {
            std::println(stderr, "{}", result.error().message);
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }
    catch (const std::exception& error)
    {
        std::fputs(error.what(), stderr);
        std::fputc('\n', stderr);
        return EXIT_FAILURE;
    }
}
