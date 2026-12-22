#ifndef RAYTRACER_IMAGE_EXTENT_HPP
#define RAYTRACER_IMAGE_EXTENT_HPP

#include <cstddef>

namespace raytracer
{

struct Extent
{
    int width = 0;
    int height = 0;

    [[nodiscard]] constexpr auto area() const -> std::size_t
    {
        return static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    }

    friend constexpr auto operator==(const Extent&, const Extent&) -> bool = default;
};

} // namespace raytracer

#endif // RAYTRACER_IMAGE_EXTENT_HPP
