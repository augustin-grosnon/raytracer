#ifndef RAYTRACER_SCENE_SHAPEINTERSECTION_HPP
#define RAYTRACER_SCENE_SHAPEINTERSECTION_HPP

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <limits>

namespace raytracer
{

inline constexpr auto infinity = std::numeric_limits<float>::infinity();

[[nodiscard]] auto intersectShape(const Shape& shape, const Ray& ray, float farthest) -> float;

[[nodiscard]] auto intersectFacet(const Facet& facet, const Ray& ray) -> bool;

[[nodiscard]] auto contains(const Shape& shape, const Vec3& point) -> bool;

struct ShapePoint
{
    Vec3 position;
    Vec3 normal;
    Vec3 tangent;
    Vec2 uv;
};

[[nodiscard]] auto shapePointAt(const Shape& shape, const Vec3& worldPosition, bool needsUv = true)
    -> ShapePoint;

} // namespace raytracer

#endif // RAYTRACER_SCENE_SHAPEINTERSECTION_HPP
