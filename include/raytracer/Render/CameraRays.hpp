#ifndef RAYTRACER_RENDER_CAMERARAYS_HPP
#define RAYTRACER_RENDER_CAMERARAYS_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

namespace raytracer
{

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct CameraRays
{
    Vec3 origin;
    Vec3 corner;
    Vec3 stepX;
    Vec3 stepY;
    Vec3 lensX;
    Vec3 lensY;

    [[nodiscard]] static auto from(const Camera& camera, Extent size) -> CameraRays;

    [[nodiscard]] auto through(const Vec2& pixel, const Vec2& lens) const -> Ray;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_CAMERARAYS_HPP
