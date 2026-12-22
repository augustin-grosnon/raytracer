#ifndef RAYTRACER_IMAGE_IMAGE_HPP
#define RAYTRACER_IMAGE_IMAGE_HPP

#include "raytracer/Image/Extent.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

using Rgba8 = std::array<std::uint8_t, 4>;

template <typename Pixel> struct Image
{
    Extent size;
    std::vector<Pixel> pixels;

    Image() = default;

    explicit Image(
        Extent extent
    )
        : size(extent)
        , pixels(extent.area())
    {
    }

    [[nodiscard]] auto operator[](
        this auto& self, int x, int y
    ) -> auto&
    {
        return self.pixels
            [(static_cast<std::size_t>(y) * static_cast<std::size_t>(self.size.width)) +
             static_cast<std::size_t>(x)];
    }
};

} // namespace raytracer

#endif // RAYTRACER_IMAGE_IMAGE_HPP
