#ifndef RAYTRACER_SCENE_ENVIRONMENT_HPP
#define RAYTRACER_SCENE_ENVIRONMENT_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <optional>

namespace raytracer
{

struct Sun
{
    Vec3 direction;
    Vec3 radiance;

    // * distance between unit directions from the center of the disc to its edge, 0 without a sun.
    float reach = 0;

    [[nodiscard]] auto contains(
        const Vec3& unit
    ) const -> bool
    {
        const auto offset = unit - direction;
        return dot(offset, offset) < reach * reach;
    }
};

struct Environment
{
    Vec3 color;
    std::optional<Image<Vec3>> image;
    Sun sun;
    float rotation = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_ENVIRONMENT_HPP
