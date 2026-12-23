#include "raytracer/Cpu/Bsdf.hpp"

#include "Support.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <numbers>
#include <string>

using raytracer::Bsdf;
using raytracer::Material;
using raytracer::MaterialKind;
using raytracer::Sampler;
using raytracer::Vec3;

namespace
{

constexpr auto samples = 1U << 16U;

struct Case
{
    std::string name;
    Material material;
    float inclination = 0;
};

auto directionAt(
    float degrees
) -> Vec3
{
    const auto angle = degrees * std::numbers::pi_v<float> / 180;
    return {std::sin(angle), 0, std::cos(angle)};
}

class BsdfTest : public testing::TestWithParam<Case>
{
protected:

    static auto finished(
        Material material
    ) -> Material
    {
        material.keptShares = raytracer::KeptShares::of(material);
        return material;
    }

    Material material_ = finished(GetParam().material);
    Bsdf bsdf_ = Bsdf::from(material_, {0.9F, 0.6F, 0.3F}, true);
    Vec3 out_ = directionAt(GetParam().inclination);
};

} // namespace

TEST_P(
    BsdfTest, SamplesAgreeWithTheEvaluation
)
{
    for (auto index = 0U; index < 2000; ++index)
    {
        Sampler sampler(1, index);
        const auto sample = bsdf_.sample(out_, sampler);

        if (!sample || sample->isExact)
        {
            continue;
        }

        const auto [reflected, density] = bsdf_.evaluate(out_, sample->direction);
        ASSERT_NEAR(density / sample->density, 1, 1e-2F);
        expectNear(reflected / density, sample->weight, 1e-2F);
    }
}

TEST_P(
    BsdfTest, SamplingAndUniformIntegrationReflectTheSameLight
)
{
    if (bsdf_.isExact)
    {
        GTEST_SKIP();
    }

    Vec3 sampled;
    Vec3 integrated;
    auto density = 0.0F;

    for (auto index = 0U; index < samples; ++index)
    {
        Sampler sampler(2, index);

        if (const auto sample = bsdf_.sample(out_, sampler))
        {
            sampled += sample->weight / samples;
        }

        const auto random = sampler.next2D();
        const auto angle = 2 * std::numbers::pi_v<float> * random.y;
        const auto z = 1 - (2 * random.x);
        const auto radius = std::sqrt(1 - (z * z));
        const auto value =
            bsdf_.evaluate(out_, {radius * std::cos(angle), radius * std::sin(angle), z});
        constexpr auto scale = 4 * std::numbers::pi_v<float> / samples;
        integrated += value.reflected * scale;
        density += value.density * scale;
    }

    expectNear(sampled, integrated, 0.02F);
    EXPECT_LT(density, 1.02F);
}

TEST_P(
    BsdfTest, NeverCreatesEnergy
)
{
    Vec3 total;

    for (auto index = 0U; index < samples; ++index)
    {
        Sampler sampler(3, index);

        if (const auto sample = bsdf_.sample(out_, sampler))
        {
            total += sample->weight / samples;
        }
    }

    EXPECT_LE(largest(total), 1.005F);
    EXPECT_GT(largest(total), 0.5F);
}

INSTANTIATE_TEST_SUITE_P(
    Materials,
    BsdfTest,
    testing::Values(
        Case{"Diffuse", {.kind = MaterialKind::Diffuse}, 30},
        Case{"Mirror", {.kind = MaterialKind::Metal}, 30},
        Case{"RoughMetal", {.kind = MaterialKind::Metal, .roughness = 0.5F}, 30},
        Case{"RoughMetalGrazing", {.kind = MaterialKind::Metal, .roughness = 0.6F}, 75},
        Case{"Glass", {.kind = MaterialKind::Glass}, 45},
        Case{"RoughGlass", {.kind = MaterialKind::Glass, .roughness = 0.5F}, 30},
        Case{"RoughGlassGrazing", {.kind = MaterialKind::Glass, .roughness = 0.6F}, 70},
        Case{
            "Bubble",
            {.kind = MaterialKind::Glass, .refractiveIndex = 1, .filmThickness = 400, .isThin = 1},
            45},
        Case{
            "ColoredMetal",
            {.kind = MaterialKind::Metal, .roughness = 0.5F, .filmThickness = 300},
            30},
        Case{"BrushedMetal", {.kind = MaterialKind::Metal, .roughness = 0.5F, .brushed = 0.8F}, 40},
        Case{"Velvet", {.kind = MaterialKind::Velvet, .roughness = 0.3F}, 30},
        Case{"VelvetGrazing", {.kind = MaterialKind::Velvet, .roughness = 0.3F}, 75},
        Case{"Paper", {.kind = MaterialKind::Paper, .through = 0.3F}, 30},
        Case{"Chalk", {.kind = MaterialKind::Diffuse, .roughness = 1}, 60},
        Case{"Plastic", {.kind = MaterialKind::Plastic, .roughness = 0.4F}, 30},
        Case{"PlasticGrazing", {.kind = MaterialKind::Plastic, .roughness = 0.4F}, 75}
    ),
    [](const auto& test) -> std::string { return test.param.name; }
);

TEST(
    GlassTest, ColorsAddUpToWhite
)
{
    Vec3 total;

    for (auto index = 0U; index < samples; ++index)
    {
        total += raytracer::colorOf((static_cast<float>(index) + 0.5F) / samples) / samples;
    }

    expectNear(total, Vec3{1}, 1e-3F);
}

TEST(
    GlassTest, BendsLightFollowingSnell
)
{
    const auto out = directionAt(40);
    const Material glass{.kind = MaterialKind::Glass};
    const auto bsdf = Bsdf::from(glass, Vec3{1}, true);

    for (auto index = 0U; index < 64; ++index)
    {
        Sampler sampler(4, index);
        const auto sample = bsdf.sample(out, sampler).value_or(Bsdf::Sample{});

        if (sample.direction.z < 0)
        {
            EXPECT_NEAR(sample.direction.x, -out.x / 1.5F, 1e-5F);
        }
        else
        {
            expectNear(sample.direction, {-out.x, 0, out.z}, 1e-5F);
        }
    }
}

TEST(
    GlassTest, ReflectsEverythingPastTheCriticalAngle
)
{
    const auto out = directionAt(60);
    const Material glass{.kind = MaterialKind::Glass};
    const auto bsdf = Bsdf::from(glass, Vec3{1}, false);

    for (auto index = 0U; index < 64; ++index)
    {
        Sampler sampler(5, index);
        const auto sample = bsdf.sample(out, sampler).value_or(Bsdf::Sample{});
        EXPECT_GT(sample.direction.z, 0);
    }
}
