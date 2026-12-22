#include "raytracer/Render/Film.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>

namespace raytracer
{

Film::Film(
    Extent extent
)
    : size(extent)
    , color(extent.area())
    , evenColor(extent.area())
    , albedo(extent.area())
    , normal(extent.area())
{
}

auto Film::average() const -> Image<Vec3>
{
    Image<Vec3> image(size);

    std::ranges::transform(color, image.pixels.begin(), [](const Vec4& total) -> Vec3 {
        return total.w > 0 ? Vec3{total.x, total.y, total.z} / total.w : Vec3{};
    });

    return image;
}

} // namespace raytracer
