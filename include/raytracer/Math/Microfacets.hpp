#ifndef RAYTRACER_MATH_MICROFACETS_HPP
#define RAYTRACER_MATH_MICROFACETS_HPP

#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer
{

// * the GGX model of a rough surface, made of tiny mirrors.
struct Microfacets
{
    float alpha;

    [[nodiscard]] auto distribution(
        float cosine
    ) const -> float
    {
        const auto base = (cosine * cosine * ((alpha * alpha) - 1)) + 1;
        return alpha * alpha / (std::numbers::pi_v<float> * base * base);
    }

    [[nodiscard]] auto masking(
        float cosine
    ) const -> float
    {
        return 1 / (1 + lambda(cosine));
    }

    [[nodiscard]] auto masking(
        float cosineOut, float cosineIn
    ) const -> float
    {
        return 1 / (1 + lambda(cosineOut) + lambda(cosineIn));
    }

    // * visible normals through a spherical cap, from Dupuy and Benyoub 2023.
    [[nodiscard]] auto sampleVisibleNormal(
        const Vec3& out, const Vec2& random
    ) const -> Vec3
    {
        const auto stretched = normalize({out.x * alpha, out.y * alpha, out.z});
        const auto around = pointOnCircle(random.x);
        const auto z = ((1 - random.y) * (1 + stretched.z)) - stretched.z;
        const auto sine = std::sqrt(std::clamp(1 - (z * z), 0.0F, 1.0F));
        const auto half = Vec3{sine * around.x, sine * around.y, z} + stretched;

        return normalize({half.x * alpha, half.y * alpha, std::max(half.z, 1e-6F)});
    }

private:

    [[nodiscard]] auto lambda(
        float cosine
    ) const -> float
    {
        const auto cosineSquared = cosine * cosine;
        const auto tangentSquared = (1 - cosineSquared) / cosineSquared;
        return (std::sqrt(1 + (alpha * alpha * tangentSquared)) - 1) / 2;
    }
};

} // namespace raytracer

#endif // RAYTRACER_MATH_MICROFACETS_HPP
