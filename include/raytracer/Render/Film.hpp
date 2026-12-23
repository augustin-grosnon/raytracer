#ifndef RAYTRACER_RENDER_FILM_HPP
#define RAYTRACER_RENDER_FILM_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cstddef>
#include <vector>

namespace raytracer
{

struct Film
{
    static constexpr auto tileSize = 16;

    Extent size;
    std::vector<Vec4> color;
    std::vector<Vec4> evenColor;
    std::vector<Vec4> albedo;

    // * the last value adds up the distances to what the camera sees, 0 for the environment.
    std::vector<Vec4> normal;

    Film() = default;

    explicit Film(Extent extent);

    [[nodiscard]] static constexpr auto tilesIn(
        Extent size
    ) -> Extent
    {
        return {
            .width = (size.width + tileSize - 1) / tileSize,
            .height = (size.height + tileSize - 1) / tileSize,
        };
    }

    [[nodiscard]] auto indexOf(
        int x, int y
    ) const -> std::size_t
    {
        return (static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width)) +
               static_cast<std::size_t>(x);
    }

    [[nodiscard]] auto average() const -> Image<Vec3>;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_FILM_HPP
