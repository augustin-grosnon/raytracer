#ifndef RAYTRACER_IMAGE_DISPLAY_HPP
#define RAYTRACER_IMAGE_DISPLAY_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cstdint>

namespace raytracer
{

struct Display
{
    enum class ToneMapping : std::uint8_t
    {
        Clip,
        Aces
    };

    float exposure = 0;
    ToneMapping toneMapping = ToneMapping::Clip;
};

[[nodiscard]] auto toDisplay(const Image<Vec3>& image, const Display& display) -> Image<Rgba8>;

} // namespace raytracer

#endif // RAYTRACER_IMAGE_DISPLAY_HPP
