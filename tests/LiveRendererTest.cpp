#include "raytracer/Viewer/LiveRenderer.hpp"

#include "Support.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <thread>

using raytracer::DeviceKind;
using raytracer::LiveRenderer;

TEST(
    LiveRendererTest, CompilesOneSceneAtATimeAndKeepsTheLastOne
)
{
    using std::chrono::milliseconds;

    std::atomic<int> running = 0;
    std::atomic<int> most = 0;
    std::atomic<int> compiled = 0;
    std::atomic<int> lastWidth = 0;
    const auto compile = [&](const std::shared_ptr<const raytracer::PreparedScene>& scene,
                             raytracer::DeviceOptions options) -> LiveRenderer::NewDevice {
        if (options.kind != DeviceKind::Cpu)
        {
            most = std::max(most.load(), ++running);
            std::this_thread::sleep_for(milliseconds(300));
            ++compiled;
            lastWidth = scene->scene.settings.size.width;
            --running;
        }

        options.kind = DeviceKind::Cpu;
        return raytracer::createDevice(scene, options);
    };

    constexpr auto opened = 12;
    auto scene = sceneFrom(
        R"(objects = ( { type = "sphere"; center = [0.0, 0.0, -3.0]; radius = 1.0;
                         material = { type = "diffuse"; }; } );)"
    );
    scene.settings.samples = 1;
    LiveRenderer live({.threads = 1}, [] -> void {}, compile);
    auto file = std::uint64_t{0};

    for (auto index = 1; index <= opened; ++index)
    {
        scene.settings.size = {.width = 16 + index, .height = 16};
        file = live.open(std::make_shared<const raytracer::Scene>(scene));
        std::this_thread::sleep_for(milliseconds(20));
    }

    auto shown = std::uint64_t{0};
    const auto isDone = [&] -> bool {
        if (const auto frame = live.takeFrame())
        {
            shown = frame->file;
        }

        return shown == file && lastWidth == 16 + opened && !live.device().isCompiling;
    };

    for (auto wait = 0; wait < 1000 && !isDone(); ++wait)
    {
        std::this_thread::sleep_for(milliseconds(10));
    }

    EXPECT_TRUE(isDone());
    EXPECT_EQ(most, 1);
    EXPECT_LT(compiled, opened / 2);
}
