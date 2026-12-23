#include "Support.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

using raytracer::Vec3;

auto Random::number(
    float low, float high
) -> float
{
    return std::uniform_real_distribution(low, high)(engine_);
}

auto Random::vector(
    float low, float high
) -> Vec3
{
    const auto x = number(low, high);
    const auto y = number(low, high);
    return {x, y, number(low, high)};
}

auto Random::ray(
    float reach
) -> raytracer::Ray
{
    const auto origin = vector(-reach, reach);
    return {.origin = origin, .direction = normalize(vector(-reach / 2, reach / 2) - origin)};
}

auto writeFile(
    std::string_view name, std::string_view text
) -> std::filesystem::path
{
    const auto* const test = testing::UnitTest::GetInstance()->current_test_info();
    auto suite = std::string(test->test_suite_name()) + "." + test->name();
    std::ranges::replace(suite, '/', '.');

    const auto folder = std::filesystem::path(testing::TempDir()) / "raytracer" / suite;
    auto path = folder / name;
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
    return path;
}

auto sceneFrom(
    std::string_view text
) -> raytracer::Scene
{
    auto loaded = raytracer::loadScene(writeFile("scene.cfg", text));

    if (!loaded)
    {
        throw std::runtime_error(loaded.error().message);
    }

    return std::move(loaded->scene);
}

auto errorFrom(
    std::string_view text
) -> std::string
{
    const auto path = writeFile("scene.cfg", text);
    const auto loaded = raytracer::loadScene(path);

    if (loaded)
    {
        return "no error";
    }

    auto message = loaded.error().message;

    if (const auto start = message.find(path.string()); start != std::string::npos)
    {
        message.replace(start, path.string().size(), "scene.cfg");
    }

    return message;
}

auto render(
    raytracer::Scene scene, raytracer::DeviceKind kind
) -> raytracer::Image<Vec3>
{
    const auto settings = scene.settings;
    const auto camera = scene.camera;
    const auto device = raytracer::createDevice(
        std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(std::move(scene))
        ),
        {.kind = kind}
    );

    if (!device)
    {
        throw std::runtime_error(device.error().message);
    }

    raytracer::Renderer renderer(**device, settings);
    renderer.start(camera, settings.size);

    while (!renderer.isDone())
    {
        renderer.advance(std::chrono::milliseconds(100));
    }

    return renderer.image();
}

auto averageOf(
    const raytracer::Image<Vec3>& image
) -> Vec3
{
    Vec3 sum;

    for (const auto& pixel : image.pixels)
    {
        sum += pixel;
    }

    return sum / static_cast<float>(image.pixels.size());
}

auto expectNear(
    const Vec3& actual, const Vec3& expected, float tolerance
) -> void
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}
