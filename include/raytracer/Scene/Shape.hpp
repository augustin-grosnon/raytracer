#ifndef RAYTRACER_SCENE_SHAPE_HPP
#define RAYTRACER_SCENE_SHAPE_HPP

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"

#include <cstdint>

namespace raytracer
{

enum class ShapeKind : std::uint32_t
{
    Sphere,
    Cylinder,
    Cone,
    Torus,
    InfiniteCylinder,
    InfiniteCone,
    Menger,
    Sierpinski,
    Tanglecube,
    Moebius
};

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Shape
{
    Vec3 roundCenter;
    float roundRadius = 0;
    Transform toWorld;
    Transform toObject;
    ShapeKind kind = ShapeKind::Sphere;

    // * the tube radius of a torus, the levels of a fractal or half the width of a ribbon.
    float parameter = 0;
    std::uint32_t material = 0;
    std::int32_t medium = none;
    std::int32_t light = none;

    [[nodiscard]] auto isRound() const -> bool
    {
        return roundRadius > 0;
    }

    [[nodiscard]] auto isBounded() const -> bool;

    [[nodiscard]] auto bounds() const -> Bounds;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SHAPE_HPP
