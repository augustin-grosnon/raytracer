#include "raytracer/Viewer/BoxTree.hpp"

#include "Support.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <gtest/gtest.h>
#include <limits>
#include <string>

namespace
{

constexpr auto side = 16;
constexpr auto endless = std::numeric_limits<float>::infinity();

auto grid() -> raytracer::BoxTree
{
    std::string objects;

    for (auto index = 0; index < side * side; ++index)
    {
        objects += std::format(
            R"({}{{ type = "sphere"; center = [{}.0, {}.0, 0.0]; radius = 0.4;
                   material = {{ type = "diffuse"; }}; }})",
            index == 0 ? "" : ",",
            index % side,
            index / side
        );
    }

    return raytracer::BoxTree(sceneFrom(std::format("objects = ({});", objects)));
}

} // namespace

TEST(
    BoxTreeTest, LeavesFewShapesToCheck
)
{
    const auto tree = grid();
    const auto levels = tree.levelsAlong({.origin = {5, 7, 9}, .direction = {0, 0, -1}}, endless);
    ASSERT_GT(levels.size(), 2);
    EXPECT_EQ(tree.total(), side * side);
    EXPECT_EQ(levels.front().left, side * side);
    EXPECT_LE(levels.back().left, 16);
    EXPECT_GE(levels.back().left, 1);

    for (auto index = std::size_t{1}; index < levels.size(); ++index)
    {
        EXPECT_LE(levels[index].left, levels[index - 1].left);
        EXPECT_EQ(levels[index].tested, levels[index].entered + levels[index].skipped.size());
    }

    EXPECT_TRUE(std::ranges::any_of(levels.back().crossed, [](const auto& box) -> bool {
        return box.lower.x <= 5 && box.upper.x >= 5 && box.lower.y <= 7 && box.upper.y >= 7;
    }));
}

TEST(
    BoxTreeTest, IsEmptyWithOnlyEndlessShapes
)
{
    const raytracer::BoxTree tree(sceneFrom(
        R"(objects = ({ type = "infiniteCylinder"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                       material = { type = "diffuse"; }; });)"
    ));
    EXPECT_EQ(tree.total(), 0);
    EXPECT_TRUE(tree.levelsAlong({.origin = {0, 0, 5}, .direction = {0, 0, -1}}, endless).empty());
}

TEST(
    BoxTreeTest, SkipsWhatTheRayMissesOrDoesNotReach
)
{
    const auto tree = grid();
    const raytracer::Ray away{.origin = {5, 7, 9}, .direction = {0, 0, 1}};
    EXPECT_EQ(tree.levelsAlong(away, endless).back().left, 0);

    const raytracer::Ray toward{.origin = {5, 7, 9}, .direction = {0, 0, -1}};
    EXPECT_EQ(tree.levelsAlong(toward, 2).back().left, 0);
}
