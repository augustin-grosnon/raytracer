#ifndef RAYTRACER_SCENE_FACET_HPP
#define RAYTRACER_SCENE_FACET_HPP

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"

#include <array>
#include <cstdint>

namespace raytracer
{

enum class FacetKind : std::uint32_t
{
    Triangle,
    Quad
};

struct Facet
{
    Vec3 origin;
    Vec3 edge1;
    Vec3 edge2;
    FacetKind kind = FacetKind::Triangle;

    [[nodiscard]] auto bounds() const -> Bounds;

    [[nodiscard]] auto area() const -> float;
};

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct FacetAttributes
{
    std::array<Vec3, 3> normals;
    std::array<Vec2, 3> uvs{Vec2{.x = 0, .y = 0}, Vec2{.x = 1, .y = 0}, Vec2{.x = 0, .y = 1}};
    std::uint32_t material = 0;
    std::int32_t medium = none;
    std::int32_t light = none;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_FACET_HPP
