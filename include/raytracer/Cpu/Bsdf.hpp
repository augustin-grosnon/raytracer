#ifndef RAYTRACER_CPU_BSDF_HPP
#define RAYTRACER_CPU_BSDF_HPP

#include "raytracer/Math/Microfacets.hpp"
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
    bool isExact = false;
    bool isFocusing = false;
    Microfacets facets;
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

    [[nodiscard]] auto turned() const -> Bsdf;

    [[nodiscard]] auto crossingGain() const -> float;

    [[nodiscard]] auto evaluate(const Vec3& out, const Vec3& in) const -> Value;

    // * the share of each color that a glossy coat reflects.
    [[nodiscard]] auto coatShareOf(const Vec3& out, const Vec3& in) const -> Vec3;

    // * the share of the light when the coat is too sharp for lamp paths to find.
    [[nodiscard]] auto sharpCoatShareOf(const Vec3& out, const Vec3& in) const -> float;

    // * a matte base, whose light LightGrid keeps without its direction.
    [[nodiscard]] auto hasBase() const -> bool;

    [[nodiscard]] auto enteringBase(const Vec3& in) const -> float;

    [[nodiscard]] auto leavingBase(const Vec3& out) const -> Vec3;

    [[nodiscard]] auto sample(const Vec3& out, Sampler& sampler) const -> std::optional<Sample>;

private:

    struct PlasticParts
    {
        float coat = 0;
        float base = 0;
        float density = 0;
    };

    [[nodiscard]] auto plasticParts(const Vec3& out, const Vec3& in) const -> PlasticParts;

    [[nodiscard]] auto kind() const -> MaterialKind;

    [[nodiscard]] auto keptShare(float cosine) const -> float;

    [[nodiscard]] auto reflectance(float cosine) const -> Vec3;

    [[nodiscard]] auto filmReflectance(float cosine) const -> Vec3;

    [[nodiscard]] auto evaluateDiffuse(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto evaluateVelvet(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto evaluateRefraction(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto sampleSmoothGlass(const Vec3& out, float random) const -> Sample;

    [[nodiscard]] auto sampleRoughGlass(const Vec3& out, Sampler& sampler) const -> Vec3;
};

[[nodiscard]] auto colorOf(float wavelength) -> Vec3;

} // namespace raytracer

#endif // RAYTRACER_CPU_BSDF_HPP
