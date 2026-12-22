#ifndef RAYTRACER_SCENE_TEXTURE_HPP
#define RAYTRACER_SCENE_TEXTURE_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>

namespace raytracer
{

enum class TextureKind : std::uint32_t
{
    Solid,
    Checker,
    Noise,
    Turbulence,
    Marble,
    Image
};

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Texture
{
    TextureKind kind = TextureKind::Solid;
    Vec3 color{1};
    float frequency = 1;
    std::uint32_t even = 0;
    std::uint32_t odd = 0;
    std::uint32_t image = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_TEXTURE_HPP
