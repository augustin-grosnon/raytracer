#include "Support.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/CausticFilm.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/CausticTarget.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <string>

using raytracer::CameraRays;
using raytracer::CausticFilm;
using raytracer::Film;
using raytracer::Vec2;

namespace
{

constexpr raytracer::Extent size{.width = 40, .height = 30};

auto cameraRays() -> CameraRays
{
    return CameraRays::from(
        {.position = {1, 2, 9}, .target = {0, 1, 0}, .fieldOfView = 50, .aperture = 0.2F}, size
    );
}

} // namespace

TEST(
    CameraRaysTest, FindsThePixelARayWentThrough
)
{
    const auto rays = cameraRays();
    constexpr Vec2 lens{.x = 0.4F, .y = 0.7F};

    for (auto y = 0; y < size.height; ++y)
    {
        for (auto x = 0; x < size.width; ++x)
        {
            const auto ray = rays.through(
                {.x = static_cast<float>(x) + 0.5F, .y = static_cast<float>(y) + 0.5F}, lens
            );
            const auto view = rays.towards(ray.origin + (ray.direction * 6), lens, size);

            ASSERT_TRUE(view.has_value());

            if (view)
            {
                EXPECT_EQ(view->pixel, static_cast<std::size_t>((y * size.width) + x));
                expectNear(view->origin, ray.origin, 1e-5F);
            }
        }
    }
}

TEST(
    CameraRaysTest, BladesCutTheLensInStraightSides
)
{
    const auto rays = CameraRays::from(
        {.position = {0, 0, 0}, .target = {0, 0, -1}, .aperture = 2, .blades = 4},
        {.width = 8, .height = 8}
    );
    auto farthest = 0.0F;

    for (auto x = 0; x < 32; ++x)
    {
        for (auto y = 0; y < 32; ++y)
        {
            const raytracer::Vec2 random{
                .x = (static_cast<float>(x) + 0.5F) / 32, .y = (static_cast<float>(y) + 0.5F) / 32};
            const auto origin = rays.through({.x = 4, .y = 4}, random).origin;
            farthest = std::max(farthest, std::abs(origin.x) + std::abs(origin.y));
        }
    }

    EXPECT_LE(farthest, 1 + 1e-5F);
    EXPECT_GT(farthest, 0.95F);
}

TEST(
    CameraRaysTest, IgnoresPointsOutsideTheImage
)
{
    const auto rays = cameraRays();

    EXPECT_FALSE(rays.towards({1, 2, 12}, {}, size));
    EXPECT_FALSE(rays.towards({30, 1, 0}, {}, size));
}

TEST(
    CausticFilmTest, SplitsShotsTheSameWayForAnyBatches
)
{
    auto shots = std::uint32_t{0};

    for (auto first = std::uint32_t{0}; first < 100; first += 5)
    {
        const auto range = CausticFilm::shotsFor({.first = first, .count = 5});
        EXPECT_EQ(range.first, shots);
        shots += range.count;
    }

    EXPECT_EQ(shots, CausticFilm::shotsFor({.first = 0, .count = 100}).count);
}

TEST(
    CausticFilmTest, AddsTheAverageLightOfAllPaths
)
{
    constexpr raytracer::Extent one{.width = 1, .height = 1};
    constexpr auto pathsPerShot = static_cast<float>(Film::tileSize * Film::tileSize);
    Film film(one);
    film.color[0] = {.x = 1, .y = 1, .z = 1, .w = 4};
    film.evenColor[0] = {.x = 0, .y = 0, .z = 0, .w = 2};

    CausticFilm caustics(one);
    caustics.count({.first = 1, .count = 3}, 1);
    caustics.even.color[0] = {.x = pathsPerShot, .y = 0, .z = 0, .w = 0};
    caustics.odd.color[0] = {.x = pathsPerShot * 2, .y = 0, .z = 0, .w = 0};
    caustics.addTo(film);

    EXPECT_FLOAT_EQ(film.color[0].x, 5);
    EXPECT_FLOAT_EQ(film.color[0].y, 1);
    EXPECT_FLOAT_EQ(film.evenColor[0].x, 2);
}

TEST(
    CausticTargetTest, SurroundsSmoothObjectsOnly
)
{
    const auto scene = [](const std::string& objects) -> raytracer::Scene {
        return sceneFrom("objects = (" + objects + ");");
    };
    const std::string glass =
        R"({ type = "sphere"; center = [1.0, 2.0, 3.0]; radius = 0.5; material = { type = "glass"; }; })";
    const std::string rough =
        R"({ type = "sphere"; center = [5.0, 0.0, 0.0]; radius = 1.0; material = { type = "metal"; roughness = 0.5; }; })";
    const std::string endless =
        R"({ type = "infiniteCylinder"; center = [0.0, 0.0, 0.0]; radius = 1.0; material = { type = "glass"; }; })";

    const auto targets = causticTargetsOf(scene(glass + "," + rough));

    ASSERT_EQ(targets.size(), 1);
    expectNear(targets[0].center, {1, 2, 3}, 1e-5F);
    EXPECT_GE(targets[0].radius, 0.5F);
    EXPECT_TRUE(causticTargetsOf(scene(rough)).empty());
    EXPECT_TRUE(causticTargetsOf(scene(glass + "," + endless)).empty());
}
