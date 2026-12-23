#ifndef RAYTRACER_VIEWER_HANDLES_HPP
#define RAYTRACER_VIEWER_HANDLES_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/SceneObject.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace raytracer
{

enum class Handle : std::uint8_t
{
    MoveX,
    MoveY,
    MoveZ,
    Turn,
    Size
};

// * the arrows, the ring and the corner around an object. Places on the screen are in pixels.
class Handles
{
public:

    static constexpr auto turnPoints = 48;

    // * empty when the object is behind the camera.
    [[nodiscard]] static auto
    around(const Vec3& center, const Camera& camera, Extent size, float pixels)
        -> std::optional<Handles>;

    [[nodiscard]] auto center() const -> const Vec2&;

    [[nodiscard]] auto tip(Handle handle) const -> const std::optional<Vec2>&;

    [[nodiscard]] auto ring() const -> const std::vector<Vec2>&;

    [[nodiscard]] auto corner() const -> const Vec2&;

    [[nodiscard]] auto at(const Vec2& mouse, float tolerance) const -> std::optional<Handle>;

    // * the placement after a drag from one place on the screen to another.
    [[nodiscard]] auto
    drag(Handle handle, const Placement& start, const Vec2& from, const Vec2& to) const
        -> Placement;

private:

    [[nodiscard]] auto alongAxis(Handle handle, const Vec2& mouse) const -> std::optional<float>;

    [[nodiscard]] auto angleAt(const Vec2& mouse) const -> std::optional<float>;

    CameraRays rays_;
    Vec3 middle_;
    Vec2 center_{};
    std::array<std::optional<Vec2>, 3> tips_;
    std::vector<Vec2> ring_;
    Vec2 corner_{};
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_HANDLES_HPP
