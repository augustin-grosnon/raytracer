#include "raytracer/Image/Display.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Parallel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace raytracer
{

namespace
{

auto acesCurve(
    float value
) -> float
{
    return (value * ((2.51F * value) + 0.03F)) / ((value * ((2.43F * value) + 0.59F)) + 0.14F);
}

auto encode(
    float value
) -> std::uint8_t
{
    if (!(value > 0))
    {
        return 0;
    }

    const auto encoded =
        value <= 0.0031308F ? value * 12.92F : (1.055F * std::pow(value, 1 / 2.4F)) - 0.055F;

    return static_cast<std::uint8_t>(std::lround(std::min(encoded, 1.0F) * 255));
}

} // namespace

auto toDisplay(
    const Image<Vec3>& image, const Display& display
) -> Image<Rgba8>
{
    Image<Rgba8> result(image.size);
    const auto exposure = std::exp2(display.exposure);
    const auto isFilmic = display.toneMapping == Display::ToneMapping::Aces;

    const auto width = static_cast<std::size_t>(image.size.width);

    parallelFor(
        static_cast<std::size_t>(image.size.height),
        hardwareThreads(),
        [&](std::size_t row) -> void {
            for (auto index = row * width; index < (row + 1) * width; ++index)
            {
                auto color = image.pixels[index] * exposure;

                if (isFilmic)
                {
                    color = {acesCurve(color.x), acesCurve(color.y), acesCurve(color.z)};
                }

                result.pixels[index] = {encode(color.x), encode(color.y), encode(color.z), 255};
            }
        }
    );

    return result;
}

} // namespace raytracer
