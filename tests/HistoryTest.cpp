#include "raytracer/Render/History.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Film.hpp"

#include <gtest/gtest.h>

namespace
{

using raytracer::CameraRays;
using raytracer::Extent;
using raytracer::Film;
using raytracer::History;
using raytracer::Vec4;

constexpr Extent size{.width = 32, .height = 16};

auto cameraAt(
    float x, Extent extent = size
) -> CameraRays
{
    return CameraRays::from({.position = {x, 0, 5}, .target = {x, 0, 0}}, extent);
}

auto wallSeenFrom(
    const CameraRays& camera, float brightness, Extent extent = size
) -> Film
{
    Film film(extent);

    for (auto y = 0; y < extent.height; ++y)
    {
        for (auto x = 0; x < extent.width; ++x)
        {
            const auto ray = camera.through(
                {.x = static_cast<float>(x) + 0.5F, .y = static_cast<float>(y) + 0.5F},
                {.x = 0, .y = 0}
            );
            const auto distance = -ray.origin.z / ray.direction.z;
            const auto index = film.indexOf(x, y);
            film.color[index] = Vec4{.x = brightness, .y = brightness, .z = brightness, .w = 1};
            film.normal[index] = Vec4{.x = 0, .y = 0, .z = 1, .w = distance};
        }
    }

    return film;
}

} // namespace

TEST(
    HistoryTest, AddsUpFramesOfTheSamePlace
)
{
    History history;
    const auto camera = cameraAt(0);
    static_cast<void>(history.add(wallSeenFrom(camera, 1), camera));
    const auto& both = history.add(wallSeenFrom(camera, 3), camera);
    const auto& pixel = both.color[both.indexOf(16, 8)];

    EXPECT_NEAR(pixel.w, 2, 1e-3F);
    EXPECT_NEAR(pixel.x / pixel.w, 2, 1e-3F);
}

TEST(
    HistoryTest, FollowsTheSceneWhenTheCameraMoves
)
{
    History history;
    static_cast<void>(history.add(wallSeenFrom(cameraAt(0), 1), cameraAt(0)));
    const auto& moved = history.add(wallSeenFrom(cameraAt(1), 1), cameraAt(1));

    EXPECT_NEAR(moved.color[moved.indexOf(2, 8)].w, 2, 1e-3F);
    EXPECT_NEAR(moved.color[moved.indexOf(31, 8)].w, 1, 1e-3F);
}

TEST(
    HistoryTest, WorksAcrossImageSizes
)
{
    constexpr Extent large{.width = 64, .height = 32};
    History history;
    static_cast<void>(history.add(wallSeenFrom(cameraAt(0), 1), cameraAt(0)));
    const auto camera = cameraAt(0, large);
    const auto& result = history.add(wallSeenFrom(camera, 1, large), camera);

    EXPECT_EQ(result.size, large);
    EXPECT_NEAR(result.color[result.indexOf(32, 16)].w, 2, 1e-3F);
}

TEST(
    HistoryTest, RefusesASurfaceAtAnotherDistance
)
{
    History history;
    const auto camera = cameraAt(0);
    static_cast<void>(history.add(wallSeenFrom(camera, 1), camera));
    auto closer = wallSeenFrom(camera, 1);

    for (auto& normal : closer.normal)
    {
        normal.w /= 2;
    }

    const auto& result = history.add(closer, camera);
    EXPECT_NEAR(result.color[result.indexOf(16, 8)].w, 1, 1e-3F);
}

TEST(
    HistoryTest, SmoothsOutlinesWithoutLeavingATrail
)
{
    const auto camera = cameraAt(0);

    const auto frame = [&](int edge) -> Film {
        auto film = wallSeenFrom(camera, 0);

        for (auto y = 0; y < size.height; ++y)
        {
            for (auto x = 0; x < edge; ++x)
            {
                const auto index = film.indexOf(x, y);
                film.color[index] = Vec4{.x = 1, .y = 1, .z = 1, .w = 1};
                film.normal[index].w /= 2;
            }
        }

        return film;
    };

    History history;

    for (auto index = 0; index < 16; ++index)
    {
        static_cast<void>(history.add(frame(16 + (index % 2)), camera));
    }

    const auto& still = history.add(frame(16), camera);
    const auto& outline = still.color[still.indexOf(16, 8)];
    EXPECT_GT(outline.x / outline.w, 0.2F);
    EXPECT_LT(outline.x / outline.w, 0.8F);

    const auto& gone = history.add(frame(0), camera);
    EXPECT_FLOAT_EQ(gone.color[gone.indexOf(16, 8)].x, 0);
    EXPECT_FLOAT_EQ(gone.color[gone.indexOf(4, 8)].x, 0);
}

TEST(
    HistoryTest, ForgetsEverything
)
{
    History history;
    const auto camera = cameraAt(0);
    static_cast<void>(history.add(wallSeenFrom(camera, 1), camera));
    history.forget();
    const auto& result = history.add(wallSeenFrom(camera, 1), camera);
    EXPECT_FLOAT_EQ(result.color[result.indexOf(16, 8)].w, 1);
}

TEST(
    HistoryTest, FollowsChangesFasterOnceFaded
)
{
    History history;
    const auto camera = cameraAt(0);

    for (auto index = 0; index < 20; ++index)
    {
        static_cast<void>(history.add(wallSeenFrom(camera, 1), camera));
    }

    history.fade();
    const auto& result = history.add(wallSeenFrom(camera, 5), camera);
    const auto& pixel = result.color[result.indexOf(16, 8)];
    EXPECT_NEAR(pixel.w, 4, 1e-3F);
    EXPECT_NEAR(pixel.x / pixel.w, 2, 1e-3F);
}
