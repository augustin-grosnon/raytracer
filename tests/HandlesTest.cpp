#include "raytracer/Viewer/Handles.hpp"

#include "Support.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/SceneObject.hpp"

#include <gtest/gtest.h>
#include <optional>

namespace
{

using raytracer::Handle;
using raytracer::Handles;
using raytracer::Vec2;
using raytracer::Vec3;

constexpr raytracer::Extent size{.width = 400, .height = 300};
constexpr raytracer::Camera camera{.position = {3, 4, 8}, .target = {0, 1, 0}};
constexpr Vec3 center{0.5F, 1, -0.5F};
constexpr auto tolerance = 9.0F;

auto handles() -> Handles
{
    return Handles::around(center, camera, size, 80).value_or(Handles{});
}

auto pixelOf(
    const Vec3& point
) -> Vec2
{
    return raytracer::CameraRays::from(camera, size).project(point).value_or(Vec2{});
}

} // namespace

TEST(
    HandlesTest, FindsTheHandleUnderTheMouse
)
{
    const auto shown = handles();
    EXPECT_EQ(shown.at(shown.tip(Handle::MoveX).value_or(Vec2{}), tolerance), Handle::MoveX);
    EXPECT_EQ(shown.at(shown.tip(Handle::MoveY).value_or(Vec2{}), tolerance), Handle::MoveY);
    EXPECT_EQ(shown.at(shown.tip(Handle::MoveZ).value_or(Vec2{}), tolerance), Handle::MoveZ);
    EXPECT_EQ(shown.at(shown.corner(), tolerance), Handle::Size);
    EXPECT_EQ(shown.at(shown.center(), tolerance), std::nullopt);
    EXPECT_EQ(shown.at({.x = 0, .y = 0}, tolerance), std::nullopt);
}

TEST(
    HandlesTest, HidesBehindTheCamera
)
{
    EXPECT_FALSE(Handles::around({6, 7, 16}, camera, size, 80));
}

TEST(
    HandlesTest, MovesAlongAnAxis
)
{
    const auto moved = handles().drag(
        Handle::MoveX,
        {.move = {1, 2, 3}},
        pixelOf(center + Vec3{0.2F, 0, 0}),
        pixelOf(center + Vec3{0.9F, 0, 0})
    );
    expectNear(moved.move, {1.7F, 2, 3}, 1e-3F);

    const auto lifted =
        handles().drag(Handle::MoveY, {}, pixelOf(center), pixelOf(center + Vec3{0, 0.6F, 0}));
    expectNear(lifted.move, {0, 0.6F, 0}, 1e-3F);
}

TEST(
    HandlesTest, TurnsLikeThePlacement
)
{
    const auto turned = handles().drag(
        Handle::Turn,
        {.turn = 170},
        pixelOf(center + Vec3{0.5F, 0, 0}),
        pixelOf(center + Vec3{0, 0, -0.5F})
    );
    EXPECT_NEAR(turned.turn, -100, 0.05F);
}

TEST(
    HandlesTest, ResizesWithTheDistanceToTheMiddle
)
{
    const auto shown = handles();
    const auto [x, y] = shown.center();
    const auto resized = shown.drag(
        Handle::Size, {.size = 1.5F}, {.x = x + 30, .y = y - 30}, {.x = x + 60, .y = y - 60}
    );
    EXPECT_NEAR(resized.size, 3, 1e-3F);
}

TEST(
    HandlesTest, KeepsTheGrabbedPointUnderTheMouse
)
{
    const auto from = pixelOf(center);
    const Vec2 to{.x = from.x + 30, .y = from.y - 20};
    const auto shift = raytracer::slideOnGround(camera, size, center, from, to).value_or(Vec3{});
    const auto seen = pixelOf(center + shift);

    EXPECT_NEAR(seen.x, to.x, 1e-2F);
    EXPECT_NEAR(seen.y, to.y, 1e-2F);
}

TEST(
    HandlesTest, SlidesTheSameWayFromEveryHeight
)
{
    for (const auto height : {-6.0F, -0.5F, 0.0F, 0.5F, 2.0F, 9.0F})
    {
        const raytracer::Camera view{.position = {0, height, 8}, .target = {0, 0, 0}};
        const Vec2 from{.x = 200, .y = 150};
        const auto up = raytracer::slideOnGround(view, size, {}, from, {.x = 200, .y = 140});
        const auto left = raytracer::slideOnGround(view, size, {}, from, {.x = 190, .y = 150});

        EXPECT_LT(up.value_or(Vec3{}).z, 0) << height;
        EXPECT_LT(left.value_or(Vec3{}).x, 0) << height;
    }
}
