#ifndef RAYTRACER_SCENE_POLYNOMIALSHAPE_HPP
#define RAYTRACER_SCENE_POLYNOMIALSHAPE_HPP

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeSurface.hpp"

namespace raytracer
{

// ! src/Gpu/Kernel/Polynomials.cl does the same on the GPU.

// * x^4 - 5x^2 + y^4 - 5y^2 + z^4 - 5z^2 + 11.8 = 0, scaled to reach 1 on every axis.
namespace tanglecube
{

[[nodiscard]] auto intersect(const Ray& ray) -> float;

[[nodiscard]] auto contains(const Vec3& point) -> bool;

[[nodiscard]] auto surfaceAt(const Vec3& point) -> ShapeSurface;

} // namespace tanglecube

namespace moebius
{

[[nodiscard]] auto intersect(const Ray& ray, float halfWidth) -> float;

[[nodiscard]] auto surfaceAt(const Vec3& point, float halfWidth) -> ShapeSurface;

} // namespace moebius

} // namespace raytracer

#endif // RAYTRACER_SCENE_POLYNOMIALSHAPE_HPP
