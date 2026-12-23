#ifndef RAYTRACER_CPU_BSDF_HPP
#define RAYTRACER_CPU_BSDF_HPP

#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"

#include <optional>

namespace raytracer
{

// ! directions are local to the surface, with z along the normal on the side of the viewer.
struct Bsdf
{
    const Material* material = nullptr;
    Vec3 color;
    bool isInside = false;

    // * reflects light in one direction only.
    bool isExact = false;
    bool isFocusing = false;
    float alpha = 0;

    // * the index on the side of the viewer, and its ratio to the index on the other side.
    float viewerIndex = 1;
    float refractiveRatio = 1;

    struct Value
    {
        Vec3 reflected;
        float density = 0;
    };

    struct Sample
    {
        Vec3 direction;
        Vec3 weight;
        float density = 0;
        bool isExact = false;
    };

    // * the wavelength goes from 0, violet, to 1, red.
    [[nodiscard]] static auto from(
        const Material& material,
        const Vec3& color,
        bool isFront,
        std::optional<float> wavelength = std::nullopt
    ) -> Bsdf;

    // ! the result points to the material.
    static auto from(
        const Material&& material,
        const Vec3& color,
        bool isFront,
        std::optional<float> wavelength = std::nullopt
    ) -> Bsdf = delete;

    // * the same surface seen from its other side.
    [[nodiscard]] auto turned() const -> Bsdf;

    // * how much a lamp path gains when it crosses the surface. Camera paths keep their
    // * brightness when they enter glass.
    [[nodiscard]] auto crossingGain() const -> float;

    [[nodiscard]] auto evaluate(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto sample(const Vec3& out, Sampler& sampler) const -> std::optional<Sample>;

private:

    [[nodiscard]] auto kind() const -> MaterialKind;

    [[nodiscard]] auto keptShare(float cosine) const -> float;

    [[nodiscard]] auto reflectance(float cosine) const -> Vec3;

    [[nodiscard]] auto filmReflectance(float cosine) const -> Vec3;

    [[nodiscard]] auto evaluateDiffuse(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto evaluateRefraction(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto sampleSmoothGlass(const Vec3& out, float random) const -> Sample;

    [[nodiscard]] auto sampleRoughGlass(const Vec3& out, Sampler& sampler) const -> Vec3;
};

// * what a single wavelength gives to red, green and blue, 1 on average.
[[nodiscard]] auto colorOf(float wavelength) -> Vec3;

} // namespace raytracer

#endif // RAYTRACER_CPU_BSDF_HPP
