#include "raytracer/App/SceneList.hpp"

#include <algorithm>
#include <filesystem>
#include <gtest/gtest.h>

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
    EXPECT_TRUE(std::ranges::is_sorted(list->files));
    EXPECT_TRUE(std::ranges::contains(list->files, std::filesystem::path(typesScene)));
    EXPECT_TRUE(std::ranges::all_of(list->files, [](const auto& file) -> bool {
        return file.extension() == ".cfg";
    }));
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
