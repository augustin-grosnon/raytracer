#include "Support.hpp"
#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <numbers>
#include <vector>

using raytracer::AliasTable;
using raytracer::Basis;
using raytracer::Sampler;
using raytracer::Transform;
using raytracer::Vec3;

TEST(
    TransformTest, AppliesTheRightmostFirst
)
{
    const auto transform = Transform::translate({1, 0, 0}) * Transform::scale({2, 2, 2});

    expectNear(transform.point({1, 1, 1}), {3, 2, 2}, 1e-6F);
}

TEST(
    TransformTest, RotatesCounterClockwiseAroundTheAxis
)
{
    expectNear(Transform::rotate({0, 1, 0}, 90).point({0, 0, 1}), {1, 0, 0}, 1e-6F);
    expectNear(Transform::rotate({0, 0, 5}, 90).point({1, 0, 0}), {0, 1, 0}, 1e-6F);
}

TEST(
    TransformTest, InverseUndoesTheTransform
)
{
    const auto transform = Transform::translate({3, -2, 5}) * Transform::rotate({1, 2, 3}, 37) *
                           Transform::scale({2, 0.5F, -3});
    const auto inverse = transform.inverse();
    Random random;

    for (auto round = 0; round < 100; ++round)
    {
        const auto point = random.vector(-10, 10);
        expectNear(inverse.point(transform.point(point)), point, 1e-4F);
    }
}

TEST(
    CircleTest, MatchesSineAndCosine
)
{
    for (auto step = 0; step <= 10000; ++step)
    {
        const auto turn = static_cast<float>(step) / 10000;
        const auto angle = 2 * std::numbers::pi * turn;
        const auto point = raytracer::pointOnCircle(turn);
        ASSERT_NEAR(point.x, std::cos(angle), 1e-6);
        ASSERT_NEAR(point.y, std::sin(angle), 1e-6);
    }
}

TEST(
    BasisTest, IsOrthonormalInEveryDirection
)
{
    Random random;

    for (auto round = 0; round < 200; ++round)
    {
        const auto normal = round == 0 ? Vec3{0, 0, -1} : normalize(random.vector(-1, 1));
        const auto basis = Basis::around(normal);

        expectNear(cross(basis.tangent, basis.bitangent), normal, 1e-5F);
        EXPECT_NEAR(dot(basis.tangent, basis.bitangent), 0, 1e-5F);
        EXPECT_NEAR(length(basis.tangent), 1, 1e-5F);
    }
}

TEST(
    SamplerTest, ReversedSobolMatchesTheDefinition
)
{
    const auto reference = [](std::uint32_t index) -> std::uint32_t {
        auto result = 0U;

        for (auto direction = 1U << 31U; index != 0; index >>= 1U, direction ^= direction >> 1U)
        {
            if ((index & 1U) != 0)
            {
                result ^= direction;
            }
        }

        return raytracer::reverseBits(result);
    };

    for (auto index = 0U; index < 5000; ++index)
    {
        ASSERT_EQ(raytracer::reversedSobol(index), reference(index)) << index;
        ASSERT_EQ(raytracer::reversedSobol(index << 17U), reference(index << 17U)) << index;
    }
}

TEST(
    SamplerTest, EverySquareOfTheGridGetsOneSample
)
{
    constexpr auto side = std::size_t{16};

    for (auto pixel = 0U; pixel < 20; ++pixel)
    {
        std::array<std::array<int, side * side>, 3> counts{};

        for (auto sample = 0U; sample < side * side; ++sample)
        {
            Sampler sampler(pixel, sample);

            for (auto& dimension : counts)
            {
                const auto point = sampler.next2D();
                ASSERT_GE(std::min(point.x, point.y), 0);
                ASSERT_LT(std::max(point.x, point.y), 1);
                const auto column = static_cast<std::size_t>(point.x * side);
                const auto row = static_cast<std::size_t>(point.y * side);
                ++dimension[(row * side) + column];
            }
        }

        for (const auto& dimension : counts)
        {
            EXPECT_EQ(std::ranges::count(dimension, 1), side * side);
        }
    }
}

TEST(
    AliasTableTest, PicksInProportionToTheWeights
)
{
    const std::vector weights{1.0F, 0.0F, 3.0F, 0.5F, 3.5F};
    const AliasTable table(weights);
    constexpr auto draws = 80000;
    std::vector<int> counts(weights.size());

    for (auto draw = 0; draw < draws; ++draw)
    {
        ++counts[table.pick((static_cast<float>(draw) + 0.5F) / draws)];
    }

    for (auto index = std::size_t{0}; index < weights.size(); ++index)
    {
        const auto expected = weights[index] / 8;
        EXPECT_FLOAT_EQ(table.probability(static_cast<std::uint32_t>(index)), expected);
        EXPECT_NEAR(static_cast<float>(counts[index]) / draws, expected, 1e-3F);
    }
}
