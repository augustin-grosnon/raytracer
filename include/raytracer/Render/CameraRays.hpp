#ifndef RAYTRACER_RENDER_CAMERARAYS_HPP
#define RAYTRACER_RENDER_CAMERARAYS_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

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
    std::uint32_t blades = 0;
    float cutShare = 0;

    [[nodiscard]] static auto from(const Camera& camera, Extent size) -> CameraRays;

    struct View
    {
        std::size_t pixel = 0;
        Vec3 origin;
        float weight = 0;
    };

    // * the pixel that sees a point through the lens, and how much light it takes from there.
    [[nodiscard]] auto towards(const Vec3& point, const Vec2& lens, Extent size) const
        -> std::optional<View>;

    [[nodiscard]] auto through(const Vec2& pixel, const Vec2& lens) const -> Ray;

    // * where a point in front of the camera appears, in pixels. It can be outside of the image.
    [[nodiscard]] auto project(const Vec3& point) const -> std::optional<Vec2>;

private:

    [[nodiscard]] auto shiftOnLens(const Vec2& random) const -> Vec3;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_CAMERARAYS_HPP
