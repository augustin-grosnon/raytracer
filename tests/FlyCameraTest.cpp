#include "raytracer/Viewer/FlyCamera.hpp"

#include "Support.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <gtest/gtest.h>

namespace
{

constexpr raytracer::Camera ahead{.position = {0, 0, 5}, .target = {0, 0, 0}};

} // namespace

TEST(
    FlyCameraTest, MovesAlongItsOwnAxes
)
{
    raytracer::FlyCamera camera(ahead);
    camera.move({1, 2, 3});

    expectNear(camera.camera().position, {1, 2, 2}, 1e-6F);
    expectNear(camera.camera().target, {1, 2, -3}, 1e-6F);
}

TEST(
    FlyCameraTest, TurnsRightAndUp
)
{
    raytracer::FlyCamera right(ahead);
    right.turn(90, 0);
    expectNear(right.camera().target, {5, 0, 5}, 1e-5F);

    raytracer::FlyCamera up(ahead);
    up.turn(0, 30);
    EXPECT_NEAR(up.camera().target.y, 2.5F, 1e-5F);
}

TEST(
    FlyCameraTest, StopsBeforeTheVertical
)
{
    raytracer::FlyCamera camera(ahead);
    camera.turn(0, 500);
    camera.turn(0, 500);

    const auto direction = normalize(camera.camera().target - camera.camera().position);
    EXPECT_GT(direction.y, 0.99F);
    EXPECT_LT(direction.z, 0);
}

TEST(
    FlyCameraTest, WorksWhenTheSceneLooksStraightDown
)
{
    raytracer::FlyCamera camera({.position = {0, 5, 0}, .target = {0, 0, 0}});
    camera.turn(10, 10);

    const auto direction = camera.camera().target - camera.camera().position;
    EXPECT_NEAR(length(direction), 5, 1e-3F);
}

TEST(
    FlyCameraTest, TurnsAroundItsTarget
)
{
    raytracer::FlyCamera camera(ahead);
    camera.orbit(90, 0);

    expectNear(camera.camera().target, {0, 0, 0}, 1e-5F);
    expectNear(camera.camera().position, {-5, 0, 0}, 1e-5F);
}

TEST(
    FlyCameraTest, ComesCloserToItsTarget
)
{
    raytracer::FlyCamera camera(ahead);
    camera.approach(0.5F);

    expectNear(camera.camera().target, {0, 0, 0}, 1e-6F);
    expectNear(camera.camera().position, {0, 0, 2.5F}, 1e-6F);
}
