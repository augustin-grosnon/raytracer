#include "raytracer/Scene/Noise.hpp"

#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <numeric>
#include <random>

namespace raytracer
{

namespace
{

constexpr auto octaves = 7;

auto makeTable() -> NoiseTable
{
    NoiseTable table{};
    // NOLINTNEXTLINE(cert-msc51-cpp,bugprone-random-generator-seed)
    std::mt19937 random(2024);
    std::uniform_real_distribution<float> unit;

    for (auto& gradient : table.gradients)
    {
        const auto z = 1 - (2 * unit(random));
        const auto angle = 2 * std::numbers::pi_v<float> * unit(random);
        const auto radius = std::sqrt(std::max(0.0F, 1 - (z * z)));
        gradient = {radius * std::cos(angle), radius * std::sin(angle), z};
    }

    for (auto& permutation : table.permutations)
    {
        std::ranges::iota(permutation, 0U);
        std::ranges::shuffle(permutation, random);
    }

    return table;
}

struct Cell
{
    std::uint32_t index;
    float offset;
    float weight;
};

auto cellAt(
    float value
) -> Cell
{
    const auto floor = std::floor(value);
    const auto offset = value - floor;

    return {
        .index = static_cast<std::uint32_t>(static_cast<std::int32_t>(floor)),
        .offset = offset,
        .weight = offset * offset * (3 - (2 * offset)),
    };
}

} // namespace

auto noiseTable() -> const NoiseTable&
{
    static const auto table = makeTable();
    return table;
}

auto noise(
    const Vec3& point
) -> float
{
    const auto& [gradients, permutations] = noiseTable();
    const std::array cells{cellAt(point.x), cellAt(point.y), cellAt(point.z)};
    auto sum = 0.0F;

    for (auto corner = 0U; corner < 8; ++corner)
    {
        const std::array<std::uint32_t, 3> step{corner & 1U, (corner >> 1U) & 1U, corner >> 2U};
        std::array<float, 3> offset{};
        auto hash = 0U;
        auto weight = 1.0F;

        for (auto axis = std::size_t{0}; axis < 3; ++axis)
        {
            const auto& cell = cells[axis];
            hash ^= permutations[axis][(cell.index + step[axis]) & 255U];
            offset[axis] = cell.offset - static_cast<float>(step[axis]);
            weight *= step[axis] == 1 ? cell.weight : 1 - cell.weight;
        }

        sum += weight * dot(gradients[hash], {offset[0], offset[1], offset[2]});
    }

    return sum;
}

auto turbulence(
    const Vec3& point
) -> float
{
    auto sum = 0.0F;
    auto weight = 1.0F;
    auto position = point;

    for (auto octave = 0; octave < octaves; ++octave)
    {
        sum += weight * noise(position);
        weight *= 0.5F;
        position *= 2;
    }

    return std::abs(sum);
}

} // namespace raytracer
