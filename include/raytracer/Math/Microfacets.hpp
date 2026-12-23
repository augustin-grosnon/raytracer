#ifndef RAYTRACER_MATH_MICROFACETS_HPP
#define RAYTRACER_MATH_MICROFACETS_HPP

#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer
{

struct Microfacets
{
    Vec2 alpha;

    [[nodiscard]] static auto of(
        float roughness, float brushed
    ) -> Microfacets
    {
        const auto alpha = roughness * roughness;
        const auto stretch = std::sqrt(1 - (0.95F * std::clamp(brushed, 0.0F, 1.0F)));

        return {
            .alpha = {
                .x = std::max(alpha * stretch, smoothest),
                .y = std::clamp(alpha / stretch, smoothest, 1.0F)}};
    }

    [[nodiscard]] auto distribution(
        const Vec3& normal
    ) const -> float
    {
        const auto x = normal.x / alpha.x;
        const auto y = normal.y / alpha.y;
        const auto base = (x * x) + (y * y) + (normal.z * normal.z);
        return 1 / (std::numbers::pi_v<float> * alpha.x * alpha.y * base * base);
    }

    [[nodiscard]] auto masking(
        const Vec3& out
    ) const -> float
    {
        return 1 / (1 + lambda(out));
    }

    [[nodiscard]] auto masking(
        const Vec3& out, const Vec3& in
    ) const -> float
    {
        return 1 / (1 + lambda(out) + lambda(in));
    }

    // * from Dupuy and Benyoub 2023.
    [[nodiscard]] auto sampleVisibleNormal(
        const Vec3& out, const Vec2& random
    ) const -> Vec3
    {
        const auto stretched = normalize({out.x * alpha.x, out.y * alpha.y, out.z});
        const auto around = pointOnCircle(random.x);
        const auto z = ((1 - random.y) * (1 + stretched.z)) - stretched.z;
        const auto sine = std::sqrt(std::clamp(1 - (z * z), 0.0F, 1.0F));
        const auto half = Vec3{sine * around.x, sine * around.y, z} + stretched;

        return normalize({half.x * alpha.x, half.y * alpha.y, std::max(half.z, 1e-6F)});
    }

private:

    static constexpr auto smoothest = 1e-3F;

    [[nodiscard]] auto lambda(
        const Vec3& direction
    ) const -> float
    {
        const auto x = direction.x * alpha.x;
        const auto y = direction.y * alpha.y;
        const auto slope = ((x * x) + (y * y)) / (direction.z * direction.z);
        return (std::sqrt(1 + slope) - 1) / 2;
    }
};

} // namespace raytracer

#endif // RAYTRACER_MATH_MICROFACETS_HPP
