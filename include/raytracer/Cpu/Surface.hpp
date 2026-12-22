#ifndef RAYTRACER_CPU_SURFACE_HPP
#define RAYTRACER_CPU_SURFACE_HPP

#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>

namespace raytracer
{

struct Surface
{
    Vec3 point;
    Vec3 outward;
    Basis shading;
    Vec2 uv;
    std::uint32_t material = 0;
    std::int32_t medium = none;
    std::int32_t light = none;
    float reach = 0;
    bool isFront = true;

    [[nodiscard]] static auto at(const Scene& scene, const Ray& ray, const Hit& hit) -> Surface;

    [[nodiscard]] auto leave(const Vec3& direction) const -> Ray;

    [[nodiscard]] auto texturePoint() const -> Vec3;
};

[[nodiscard]] auto
offsetPoint(const Vec3& point, const Vec3& outward, const Vec3& direction, float reach) -> Vec3;

} // namespace raytracer

#endif // RAYTRACER_CPU_SURFACE_HPP
