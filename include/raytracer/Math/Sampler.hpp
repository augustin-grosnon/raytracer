#ifndef RAYTRACER_MATH_SAMPLER_HPP
#define RAYTRACER_MATH_SAMPLER_HPP

#include "raytracer/Math/Vec3.hpp"

#include <bit>
#include <cstdint>

namespace raytracer
{

[[nodiscard]] constexpr auto mixBits(
    std::uint32_t value
) -> std::uint32_t
{
    value ^= value >> 16U;
    value *= 0x85ebca6bU;
    value ^= value >> 13U;
    value *= 0xc2b2ae35U;
    value ^= value >> 16U;
    return value;
}

[[nodiscard]] constexpr auto combineBits(
    std::uint32_t seed, std::uint32_t value
) -> std::uint32_t
{
    return seed ^ (value + 0x9e3779b9U + (seed << 6U) + (seed >> 2U));
}

[[nodiscard]] constexpr auto reverseBits(
    std::uint32_t value
) -> std::uint32_t
{
    value = std::byteswap(value);
    value = ((value & 0x0f0f0f0fU) << 4U) | ((value >> 4U) & 0x0f0f0f0fU);
    value = ((value & 0x33333333U) << 2U) | ((value >> 2U) & 0x33333333U);
    return ((value & 0x55555555U) << 1U) | ((value >> 1U) & 0x55555555U);
}

// * second Sobol dimension with its bits reversed, from Ahmed 2024.
[[nodiscard]] constexpr auto reversedSobol(
    std::uint32_t index
) -> std::uint32_t
{
    index ^= index >> 16U;
    index ^= (index & 0xff00ff00U) >> 8U;
    index ^= (index & 0xf0f0f0f0U) >> 4U;
    index ^= (index & 0xccccccccU) >> 2U;
    index ^= (index & 0xaaaaaaaaU) >> 1U;
    return index;
}

// * Owen scrambling of a value whose bits are reversed, from Burley 2020 with Vegdahl's constants.
[[nodiscard]] constexpr auto scrambleReversed(
    std::uint32_t value, std::uint32_t seed
) -> std::uint32_t
{
    value ^= value * 0x3d20adeaU;
    value += seed;
    value *= (seed >> 16U) | 1U;
    value ^= value * 0x05526c56U;
    value ^= value * 0x53a22864U;
    return value;
}

class Sampler
{
public:

    constexpr Sampler(
        std::uint32_t pixel, std::uint32_t sample
    )
        : seed_(mixBits(pixel + 1))
        , reversedSample_(reverseBits(sample))
    {
    }

    [[nodiscard]] constexpr auto next2D() -> Vec2
    {
        const auto seed = mixBits(combineBits(seed_, dimension_++));
        const auto index = reverseBits(scrambleReversed(reversedSample_, seed));

        return {
            .x = toUnit(reverseBits(scrambleReversed(index, mixBits(seed + 1)))),
            .y = toUnit(reverseBits(scrambleReversed(reversedSobol(index), mixBits(seed + 2)))),
        };
    }

    [[nodiscard]] constexpr auto next1D() -> float
    {
        const auto seed = mixBits(combineBits(seed_, dimension_++));
        const auto index = reverseBits(scrambleReversed(reversedSample_, seed));

        return toUnit(reverseBits(scrambleReversed(index, mixBits(seed + 1))));
    }

    [[nodiscard]] constexpr auto nextIndependent() -> float
    {
        return toUnit(mixBits(combineBits(seed_, dimension_++) ^ reversedSample_));
    }

private:

    [[nodiscard]] static constexpr auto toUnit(
        std::uint32_t value
    ) -> float
    {
        return static_cast<float>(value >> 8U) * 0x1p-24F;
    }

    std::uint32_t seed_;
    std::uint32_t reversedSample_;
    std::uint32_t dimension_ = 0;
};

} // namespace raytracer

#endif // RAYTRACER_MATH_SAMPLER_HPP
