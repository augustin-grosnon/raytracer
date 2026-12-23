#include "raytracer/Viewer/Explorer.hpp"

#include "Support.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Viewer/PathStory.hpp"

#include <algorithm>
#include <array>
#include <gtest/gtest.h>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using raytracer::Explorer;
using raytracer::Extent;
using raytracer::StoryEvent;
using raytracer::StoryStep;
using raytracer::StoryTurn;
using raytracer::Vec2;
using raytracer::Vec3;

constexpr Extent size{.width = 32, .height = 32};
constexpr Vec2 middle{.x = 16, .y = 16};

constexpr std::string_view room = R"(
    camera = { position = [0.0, 1.0, 8.0]; target = [0.0, 1.0, 0.0]; fieldOfView = 40.0; };
    materials = {
        ground = { type = "diffuse"; };
        glass = { type = "glass"; };
        lamp = { type = "light"; intensity = 10.0; };
    };
    objects = (
        { type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0]; v = [0.0, 0.0, -18.0];
          material = "ground"; },
        { type = "quad"; corner = [-9.0, 0.0, -4.0]; u = [18.0, 0.0, 0.0]; v = [0.0, 9.0, 0.0];
          material = "ground"; },
        { type = "sphere"; center = [0.0, 1.0, 0.0]; radius = 1.0; material = "glass"; },
        { type = "sphere"; center = [0.0, 6.0, 0.0]; radius = 0.5; material = "lamp"; }
    );
)";

class ExplorerTest : public testing::Test
{
protected:

    [[nodiscard]] auto explorer() const -> const Explorer&
    {
        return explorer_;
    }

    [[nodiscard]] auto camera() const -> const raytracer::Camera&
    {
        return scene_->scene.camera;
    }

private:

    std::shared_ptr<const raytracer::PreparedScene> scene_ =
        std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(sceneFrom(room))
        );
    Explorer explorer_{
        scene_,
        std::array{
            raytracer::SceneObject{.name = "walls", .count = 2},
            raytracer::SceneObject{.name = "glass", .isShape = true},
        }};
};

auto isConnected(
    const std::vector<StoryStep>& steps
) -> bool
{
    auto place = steps.front().to;

    return std::ranges::all_of(steps.begin() + 1, steps.end(), [&](const StoryStep& step) -> bool {
        const auto isAttached = length(step.from - place) < 1e-3F;
        const auto isLook =
            step.event == StoryEvent::LampSeen || step.event == StoryEvent::LampHidden ||
            step.event == StoryEvent::CameraSeen || step.event == StoryEvent::CameraHidden;
        place = isLook ? place : step.to;
        return isAttached;
    });
}

} // namespace

TEST_F(
    ExplorerTest, FindsWhatAPixelShows
)
{
    const auto surface = explorer().look(camera(), size, middle);
    const auto [point, material] =
        surface
            .transform([](const auto& seen) -> std::pair<Vec3, int> {
                return {seen.surface.point, static_cast<int>(seen.surface.material)};
            })
            .value_or(std::pair{Vec3{}, -1});
    expectNear(point, {0, 1, 1}, 0.02F);

    const auto map = explorer().map(camera(), size).materials;
    EXPECT_EQ((map[16, 16]), material);
    EXPECT_NE((map[16, 30]), (map[16, 16]));

    const auto objects = explorer().map(camera(), size).objects;
    EXPECT_EQ((objects[16, 16]), 1);
    EXPECT_EQ((objects[16, 30]), 0);
}

TEST_F(
    ExplorerTest, KnowsWhatHidesAPoint
)
{
    EXPECT_TRUE(explorer().isHidden({0, 1, -3}, {0, 1, 8}));
    EXPECT_FALSE(explorer().isHidden({3, 1, -3}, {3, 1, 8}));
}

TEST_F(
    ExplorerTest, TellsAPathFromTheCamera
)
{
    for (auto sample = 0U; sample < 32; ++sample)
    {
        const auto story = explorer().cameraPath(camera(), size, middle, 0.2F, sample);
        const auto& steps = story.steps;
        ASSERT_GE(steps.size(), 3);
        EXPECT_EQ(steps[0].event, StoryEvent::Pixel);
        expectNear(steps[0].from, camera().position, 1e-4F);
        EXPECT_EQ(steps[1].event, StoryEvent::Hit);
        EXPECT_TRUE(isConnected(steps));
        expectNear(steps.back().total, story.color, 1e-4F);

        EXPECT_EQ(steps[1].turn == StoryTurn::Through, steps[2].to.z < steps[1].to.z);
    }
}

TEST_F(
    ExplorerTest, AveragesToTheColorOfThePixel
)
{
    constexpr Vec2 ground{.x = 28, .y = 26};
    constexpr auto count = 4096U;
    Vec3 total;

    for (auto sample = 0U; sample < count; ++sample)
    {
        total += explorer().cameraPath(camera(), size, ground, 0.2F, sample).color;
    }

    auto scene = explorer().scene().scene;
    scene.settings.size = size;
    scene.settings.samples = 1024;
    const auto image = render(scene, raytracer::DeviceKind::Cpu);
    expectNear(total / static_cast<float>(count), (image[28, 26]), 0.06F * (image[28, 26]).x);
}

TEST_F(
    ExplorerTest, TellsPathsFromLamps
)
{
    const auto stories = explorer().lampPaths(camera(), size, 0, 8);
    ASSERT_EQ(stories.size(), 8);

    for (const auto& story : stories)
    {
        EXPECT_EQ(story.steps.front().event, StoryEvent::Emission);
        EXPECT_EQ(story.steps[1].event, StoryEvent::Hit);
        EXPECT_TRUE(isConnected(story.steps));
        EXPECT_TRUE(std::ranges::contains(story.steps, StoryEvent::CameraSeen, &StoryStep::event));
    }
}
