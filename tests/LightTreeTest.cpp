#include "Support.hpp"
#include "raytracer/Cpu/LightChoice.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <cstddef>
#include <format>
#include <gtest/gtest.h>
#include <string>
#include <vector>

using raytracer::PreparedScene;

namespace
{

constexpr auto lampCount = std::size_t{40};

auto sceneWithLamps() -> PreparedScene
{
    Random random;
    std::string objects;

    for (auto index = std::size_t{0}; index < lampCount; ++index)
    {
        const auto at = random.vector(-5, 5);
        const auto u = random.vector(-0.5F, 0.5F);
        const auto v = random.vector(-0.5F, 0.5F);
        objects += index % 2 == 0
                       ? std::format(
                             R"({}{{ type = "sphere"; center = [{:f}, {:f}, {:f}]; radius = 0.2;)",
                             index == 0 ? "" : ",",
                             at.x,
                             at.y,
                             at.z
                         )
                       : std::format(
                             R"(,{{ type = "quad"; corner = [{:f}, {:f}, {:f}];
                                   u = [{:f}, {:f}, {:f}]; v = [{:f}, {:f}, {:f}];)",
                             at.x,
                             at.y,
                             at.z,
                             u.x,
                             u.y,
                             u.z,
                             v.x,
                             v.y,
                             v.z
                         );
        objects += R"( material = { type = "light"; }; })";
    }

    return PreparedScene::from(sceneFrom("objects = (" + objects + ");"));
}

} // namespace

TEST(
    LightTreeTest, PicksLampsAsOftenAsItSays
)
{
    const auto prepared = sceneWithLamps();
    ASSERT_EQ(prepared.lights.size(), lampCount);
    Random random;

    for (auto point = 0; point < 20; ++point)
    {
        const auto from = random.vector(-8, 8);
        constexpr auto picks = 20'000U;
        std::vector<int> counts(lampCount);

        for (auto pick = 0U; pick < picks; ++pick)
        {
            raytracer::Sampler sampler(7, pick);

            if (const auto choice = chooseLight(prepared, from, sampler))
            {
                ++counts[choice->index];
                EXPECT_FLOAT_EQ(
                    choice->probability, lightProbability(prepared, choice->index, from)
                );
            }
        }

        for (auto index = std::size_t{0}; index < lampCount; ++index)
        {
            EXPECT_NEAR(
                static_cast<float>(counts[index]) / picks,
                lightProbability(prepared, index, from),
                0.01F
            );
        }
    }
}

TEST(
    LightTreeTest, ReachesEveryLampThatShinesOnAPoint
)
{
    const auto prepared = sceneWithLamps();
    Random random;

    for (auto point = 0; point < 2'000; ++point)
    {
        const auto from = random.vector(-8, 8);

        for (auto index = std::size_t{0}; index < lampCount; ++index)
        {
            const auto& light = prepared.lights[index];
            const auto isFacing = light.kind == raytracer::LightKind::Sphere ||
                                  dot(from - light.center, light.normal) > 1e-3F;

            if (isFacing)
            {
                EXPECT_GT(lightProbability(prepared, index, from), 0) << index;
            }
        }
    }
}
