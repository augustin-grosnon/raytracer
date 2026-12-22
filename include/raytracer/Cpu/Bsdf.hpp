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
    MaterialKind kind = MaterialKind::Diffuse;
    Vec3 color;
    float alpha = 0;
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

    [[nodiscard]] static auto from(const Material& material, const Vec3& color, bool isFront)
        -> Bsdf;

    [[nodiscard]] auto isExact() const -> bool;

    [[nodiscard]] auto evaluate(const Vec3& out, const Vec3& in) const -> Value;

    [[nodiscard]] auto sample(const Vec3& out, Sampler& sampler) const -> std::optional<Sample>;
};

} // namespace raytracer

#endif // RAYTRACER_CPU_BSDF_HPP
