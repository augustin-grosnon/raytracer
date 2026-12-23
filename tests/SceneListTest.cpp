#include "raytracer/App/SceneList.hpp"

#include "Support.hpp"

#include <algorithm>
#include <filesystem>
#include <gtest/gtest.h>
#include <optional>

namespace
{

using raytracer::SceneList;

constexpr auto sceneFolder = PROJECT_DIRECTORY "/scenes";
constexpr auto typesScene = PROJECT_DIRECTORY "/scenes/materials/types.cfg";

} // namespace

TEST(
    SceneListTest, ListsTheScenesOfAFolderAndItsSubfolders
)
{
    const auto list = SceneList::around(sceneFolder);
    ASSERT_TRUE(list) << list.error().message;

    EXPECT_EQ(list->current, 0);
    EXPECT_TRUE(std::ranges::contains(list->files, std::filesystem::path(typesScene)));
    EXPECT_TRUE(std::ranges::all_of(list->files, [](const auto& file) -> bool {
        return file.extension() == ".cfg";
    }));
}

TEST(
    SceneListTest, ListsFoldersNamedAfterAYearLast
)
{
    const auto list = SceneList::around(sceneFolder);
    ASSERT_TRUE(list) << list.error().message;

    EXPECT_EQ(list->files.front().parent_path().filename(), "camera");
    EXPECT_EQ(list->files.back().parent_path().filename(), "2024");
}

TEST(
    SceneListTest, AddsAFileAfterItsNeighbors
)
{
    SceneList list{.files = {"a/1.cfg", "a/2.cfg", "b/1.cfg"}, .current = 2};

    EXPECT_EQ(list.add("a/2.cfg"), 1);
    EXPECT_EQ(list.add("a/1-edit.cfg"), 2);
    EXPECT_EQ(list.current, 3);
    EXPECT_EQ(list.add("c/1.cfg"), 4);
    EXPECT_EQ(list.current, 3);
}

TEST(
    SceneListTest, FindsASceneWithTheSameContent
)
{
    const SceneList list{.files = {writeFile("a.cfg", "one"), writeFile("b.cfg", "two")}};

    EXPECT_EQ(list.find(writeFile("copy.cfg", "two")), 1);
    EXPECT_EQ(list.find(writeFile("other.cfg", "six")), std::nullopt);
}

TEST(
    SceneListTest, StartsAtTheGivenSceneAmongItsNeighbors
)
{
    const auto scene = std::filesystem::path(typesScene);
    const auto list = SceneList::around(scene);
    ASSERT_TRUE(list) << list.error().message;

    EXPECT_EQ(list->files[list->current], scene);
    EXPECT_GT(list->files.size(), 1);
    EXPECT_TRUE(std::ranges::all_of(list->files, [&](const auto& file) -> bool {
        return file.parent_path() == scene.parent_path();
    }));
}

TEST(
    SceneListTest, KeepsAMissingScene
)
{
    const auto list = SceneList::around(PROJECT_DIRECTORY "/scenes/missing.cfg");
    ASSERT_TRUE(list) << list.error().message;
    EXPECT_EQ(list->files.size(), 1);
}

TEST(
    SceneListTest, RejectsAFolderWithoutScenes
)
{
    EXPECT_FALSE(SceneList::around(std::filesystem::path(PROJECT_DIRECTORY) / "tests"));
}
