#include "Figures.hpp"

#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Denoiser.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace walkthrough
{

namespace
{

using raytracer::Device;
using raytracer::Film;
using raytracer::Image;
using raytracer::Rgba8;
using raytracer::Scene;
using raytracer::Vec3;
using raytracer::Vec4;

constexpr std::array sampleCounts{1U, 4U, 16U, 64U, 256U, 1024U};
constexpr std::array depths{1, 2, 3, 4, 6, 50};
constexpr auto referenceSamples = 4096U;
constexpr auto depthSamples = 256U;
constexpr auto denoiserSamples = 16U;
constexpr auto mostSamples = 4000;
constexpr auto noiseThreshold = 0.05F;

auto deviceFor(
    const Scene& scene
) -> std::unique_ptr<Device>
{
    auto device = raytracer::createDevice(
        std::make_shared<const raytracer::PreparedScene>(raytracer::PreparedScene::from(scene)), {}
    );

    if (!device)
    {
        throw std::runtime_error(device.error().message);
    }

    return *std::move(device);
}

auto addSamples(
    Device& device, const Scene& scene, raytracer::SampleRange samples
) -> void
{
    std::vector<std::uint32_t> tiles(Film::tilesIn(scene.settings.size).area());
    std::ranges::iota(tiles, 0U);
    device.render(tiles, samples);
}

auto save(
    const Image<Vec3>& image, const std::filesystem::path& path
) -> void
{
    if (const auto saved = raytracer::saveImage(image, {}, path); !saved)
    {
        throw std::runtime_error(saved.error().message);
    }
}

auto averageOf(
    const Film& film, const std::vector<Vec4>& totals
) -> Image<Vec3>
{
    Image<Vec3> result(film.size);

    std::ranges::transform(
        totals,
        film.color,
        result.pixels.begin(),
        [](const Vec4& total, const Vec4& color) -> Vec3 {
            return Vec3{total.x, total.y, total.z} / color.w;
        }
    );

    return result;
}

auto differenceBetween(
    const Image<Vec3>& image, const Image<Vec3>& reference
) -> double
{
    const auto shown = raytracer::toDisplay(image, {});
    const auto expected = raytracer::toDisplay(reference, {});
    auto sum = 0.0;

    for (const auto& [a, b] : std::views::zip(shown.pixels, expected.pixels))
    {
        for (auto channel = std::size_t{0}; channel < 3; ++channel)
        {
            const auto difference = static_cast<double>(a.at(channel) - b.at(channel));
            sum += difference * difference;
        }
    }

    return std::sqrt(sum / static_cast<double>(shown.pixels.size() * 3));
}

auto drawSamples(
    const Scene& scene, const std::filesystem::path& folder
) -> std::string
{
    const auto device = deviceFor(scene);
    std::vector<Image<Vec3>> images;
    auto taken = 0U;
    device->start(scene.camera, scene.settings.size);

    for (const auto count : sampleCounts)
    {
        addSamples(*device, scene, {.first = taken, .count = count - taken});
        taken = count;
        images.push_back(device->film().average());
        save(images.back(), folder / std::format("samples-{}.jpg", count));
    }

    device->start(scene.camera, scene.settings.size);
    addSamples(*device, scene, {.first = taken, .count = referenceSamples});
    const auto reference = device->film().average();
    std::string json;

    for (const auto& [count, image] : std::views::zip(sampleCounts, images))
    {
        json += std::format(
            R"({}{{"samples":{},"noise":{:.2f}}})",
            json.empty() ? "" : ",",
            count,
            differenceBetween(image, reference)
        );
    }

    return std::format(R"({{"reference":{},"steps":[{}]}})", referenceSamples, json);
}

auto drawDepths(
    Scene scene, const std::filesystem::path& folder
) -> std::string
{
    std::string json;

    for (const auto depth : depths)
    {
        scene.settings.depth = depth;
        const auto device = deviceFor(scene);
        device->start(scene.camera, scene.settings.size);
        addSamples(*device, scene, {.first = 0, .count = depthSamples});
        save(raytracer::denoise(device->film()), folder / std::format("depth-{}.jpg", depth));
        json += std::format("{}{}", json.empty() ? "" : ",", depth);
    }

    return std::format("[{}]", json);
}

auto drawDenoiser(
    const Scene& scene, const std::filesystem::path& folder
) -> std::string
{
    const auto device = deviceFor(scene);
    device->start(scene.camera, scene.settings.size);
    addSamples(*device, scene, {.first = 0, .count = denoiserSamples});

    const auto& film = device->film();
    auto normals = averageOf(film, film.normal);

    for (auto& normal : normals.pixels)
    {
        const auto shade = [](float value) -> float {
            return std::pow(std::clamp((value + 1) / 2, 0.0F, 1.0F), 2.2F);
        };
        normal = {shade(normal.x), shade(normal.y), shade(normal.z)};
    }

    save(film.average(), folder / "denoiser-before.jpg");
    save(averageOf(film, film.albedo), folder / "denoiser-colors.jpg");
    save(normals, folder / "denoiser-normals.jpg");
    save(raytracer::denoise(film), folder / "denoiser-after.jpg");
    return std::format(R"({{"samples":{}}})", denoiserSamples);
}

auto drawSampleMap(
    const Scene& scene, const std::filesystem::path& folder
) -> std::string
{
    auto settings = scene.settings;
    settings.samples = mostSamples;
    settings.noiseThreshold = noiseThreshold;
    settings.denoise = false;

    const auto device = deviceFor(scene);
    raytracer::Renderer renderer(*device, settings);
    renderer.start(scene.camera, settings.size);

    while (!renderer.isDone())
    {
        renderer.advance(std::chrono::milliseconds(200));
    }

    const auto& film = device->film();
    const auto [fewest, most] = std::ranges::minmax(film.color, {}, &Vec4::w);
    const auto total =
        std::ranges::fold_left(film.color, 0.0, [](double sum, const Vec4& pixel) -> double {
            return sum + pixel.w;
        });
    Image<Vec3> map(film.size);

    std::ranges::transform(film.color, map.pixels.begin(), [&](const Vec4& pixel) -> Vec3 {
        const auto level = std::log(pixel.w / fewest.w) / std::log(most.w / fewest.w);
        return Vec3{0.006F, 0.007F, 0.009F} + (Vec3{1, 0.66F, 0.19F} * (level * level));
    });

    save(map, folder / "adaptive-map.jpg");
    save(renderer.image(), folder / "adaptive-render.jpg");

    return std::format(
        R"({{"threshold":{},"limit":{},"fewest":{},"most":{},"average":{:.0f}}})",
        noiseThreshold,
        mostSamples,
        fewest.w,
        most.w,
        total / static_cast<double>(film.color.size())
    );
}

} // namespace

auto drawFigures(
    const Scene& scene, const std::filesystem::path& folder
) -> std::string
{
    std::filesystem::create_directories(folder);

    return std::format(
        R"({{"samples":{},"depths":{},"denoiser":{},"adaptive":{}}})",
        drawSamples(scene, folder),
        drawDepths(scene, folder),
        drawDenoiser(scene, folder),
        drawSampleMap(scene, folder)
    );
}

} // namespace walkthrough
