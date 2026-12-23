#include "raytracer/Viewer/Handles.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/SceneObject.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>
#include <vector>

namespace raytracer
{

namespace
{

constexpr std::array axes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
constexpr auto ringShare = 0.72F;
constexpr auto cornerShare = 0.8F;
constexpr auto smallestSize = 0.01F;
constexpr Vec2 middleOfLens{.x = 0, .y = 0};

auto distanceBetween(
    const Vec2& a, const Vec2& b
) -> float
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

auto distanceToSegment(
    const Vec2& point, const Vec2& from, const Vec2& to
) -> float
{
    const Vec2 along{.x = to.x - from.x, .y = to.y - from.y};
    const auto squared = (along.x * along.x) + (along.y * along.y);
    const auto share =
        squared > 0 ? (((point.x - from.x) * along.x) + ((point.y - from.y) * along.y)) / squared
                    : 0.0F;
    const auto inside = std::clamp(share, 0.0F, 1.0F);
    return distanceBetween(
        point, {.x = from.x + (along.x * inside), .y = from.y + (along.y * inside)}
    );
}

} // namespace

auto Handles::around(
    const Vec3& center, const Camera& camera, Extent size, float pixels
) -> std::optional<Handles>
{
    Handles result;
    result.rays_ = CameraRays::from(camera, size);
    result.middle_ = center;
    const auto& rays = result.rays_;
    const auto place = rays.project(center);

    if (!place)
    {
        return std::nullopt;
    }

    const auto forward = cross(rays.stepX, rays.stepY);
    const auto share = dot(center - rays.origin, forward) / dot(rays.corner, forward);
    const auto reach = pixels * length(rays.stepX) * share;

    result.center_ = *place;
    result.corner_ = {
        .x = place->x + (pixels * cornerShare),
        .y = place->y - (pixels * cornerShare),
    };

    for (auto axis = std::size_t{0}; axis < axes.size(); ++axis)
    {
        result.tips_[axis] = rays.project(center + (axes[axis] * reach));
    }

    for (auto point = 0; point <= turnPoints; ++point)
    {
        const auto angle = 2 * std::numbers::pi_v<float> * static_cast<float>(point) / turnPoints;
        const Vec3 offset{std::cos(angle), 0, -std::sin(angle)};

        if (const auto seen = rays.project(center + (offset * (reach * ringShare))))
        {
            result.ring_.push_back(*seen);
        }
    }

    return result;
}

auto Handles::center() const -> const Vec2&
{
    return center_;
}

auto Handles::tip(
    Handle handle
) const -> const std::optional<Vec2>&
{
    return tips_.at(static_cast<std::size_t>(handle));
}

auto Handles::ring() const -> const std::vector<Vec2>&
{
    return ring_;
}

auto Handles::corner() const -> const Vec2&
{
    return corner_;
}

auto Handles::at(
    const Vec2& mouse, float tolerance
) const -> std::optional<Handle>
{
    std::optional<Handle> nearest;
    auto best = tolerance;
    const auto consider = [&](Handle handle, float distance) -> void {
        if (distance < best)
        {
            best = distance;
            nearest = handle;
        }
    };

    for (auto index = std::size_t{1}; index < ring_.size(); ++index)
    {
        consider(Handle::Turn, distanceToSegment(mouse, ring_[index - 1], ring_[index]));
    }

    for (const auto handle : {Handle::MoveX, Handle::MoveY, Handle::MoveZ})
    {
        if (const auto& end = tip(handle))
        {
            const auto isFar = distanceBetween(mouse, center_) > tolerance * 1.5F;
            consider(
                handle,
                isFar ? distanceToSegment(mouse, center_, *end)
                      : std::numeric_limits<float>::infinity()
            );
        }
    }

    consider(Handle::Size, distanceBetween(mouse, corner_));
    return nearest;
}

auto Handles::alongAxis(
    Handle handle, const Vec2& mouse
) const -> std::optional<float>
{
    const auto axis = axes.at(static_cast<std::size_t>(handle));
    const auto ray = rays_.through(mouse, middleOfLens);
    const auto offset = middle_ - ray.origin;
    const auto cosine = dot(axis, ray.direction);
    const auto spread = 1 - (cosine * cosine);

    if (spread < 1e-3F)
    {
        return std::nullopt;
    }

    const auto along = ((cosine * dot(ray.direction, offset)) - dot(axis, offset)) / spread;
    const auto isAhead = dot(ray.direction, offset + (axis * along)) > 0;
    return isAhead ? std::optional(along) : std::nullopt;
}

auto Handles::angleAt(
    const Vec2& mouse
) const -> std::optional<float>
{
    const auto ray = rays_.through(mouse, middleOfLens);
    const auto distance = (middle_.y - ray.origin.y) / ray.direction.y;

    if (!(distance > 0) || !std::isfinite(distance))
    {
        return std::nullopt;
    }

    const auto offset = ray.at(distance) - middle_;
    return std::atan2(-offset.z, offset.x) * 180 / std::numbers::pi_v<float>;
}

auto Handles::drag(
    Handle handle, const Placement& start, const Vec2& from, const Vec2& to
) const -> Placement
{
    auto result = start;

    switch (handle)
    {
    case Handle::MoveX:
    case Handle::MoveY:
    case Handle::MoveZ: {
        const auto before = alongAxis(handle, from);
        const auto after = alongAxis(handle, to);

        if (before && after)
        {
            result.move += axes.at(static_cast<std::size_t>(handle)) * (*after - *before);
        }
        break;
    }

    case Handle::Turn: {
        const auto before = angleAt(from);
        const auto after = angleAt(to);

        if (before && after)
        {
            result.turn = std::remainder(start.turn + *after - *before, 360.0F);
        }
        break;
    }

    case Handle::Size: {
        const auto before = std::max(distanceBetween(from, center_), 1.0F);
        const auto after = distanceBetween(to, center_);
        result.size = std::max(start.size * after / before, smallestSize);
        break;
    }
    }

    return result;
}

auto slideOnGround(
    const Camera& camera, Extent size, const Vec3& point, const Vec2& from, const Vec2& to
) -> std::optional<Vec3>
{
    constexpr auto flattestView = -0.25F;
    constexpr auto longestWay = 8.0F;
    const auto rays = CameraRays::from(camera, size);
    const auto offset = point - rays.origin;

    if (offset.y < flattestView * length(offset))
    {
        const auto ray = rays.through(to, middleOfLens);
        const auto distance = offset.y / ray.direction.y;

        if (!(distance > 0) || distance * length(ray.direction) > longestWay * length(offset))
        {
            return std::nullopt;
        }

        const auto shift = ray.at(distance) - point;
        return Vec3{shift.x, 0, shift.z};
    }

    // ! seen from below or from the side, the ground under the mouse runs the wrong way.
    const auto flat = [](const Vec3& value) -> Vec3 { return {value.x, 0, value.z}; };
    const auto forward = normalize(camera.target - camera.position);
    const auto ahead = flat(forward);
    const auto away = normalize(dot(ahead, ahead) > 0.04F ? ahead : flat(-rays.stepY));
    const auto depth = dot(offset, forward) / dot(rays.corner, forward);
    const auto perPixel = length(rays.stepX) * depth;

    return (normalize(flat(rays.stepX)) * ((to.x - from.x) * perPixel)) +
           (away * ((from.y - to.y) * perPixel * 2));
}

} // namespace raytracer
