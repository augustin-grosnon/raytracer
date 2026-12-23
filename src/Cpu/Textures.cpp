#include "raytracer/Cpu/Textures.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Noise.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

auto wrap(
    int value, int size
) -> int
{
    const auto remainder = value % size;
    return remainder < 0 ? remainder + size : remainder;
}

template <typename Decode>
auto sampleImage(
    const Image<Rgba8>& image, const Vec2& uv, const Decode& decode
) -> Vec3
{
    const auto x = (uv.x * static_cast<float>(image.size.width)) - 0.5F;
    const auto y = ((1 - uv.y) * static_cast<float>(image.size.height)) - 0.5F;
    const auto left = std::floor(x);
    const auto top = std::floor(y);
    const auto right = x - left;
    const auto bottom = y - top;

    const auto texel = [&](int offsetX, int offsetY) -> Vec3 {
        const auto& pixel = image
            [wrap(static_cast<int>(left) + offsetX, image.size.width),
             wrap(static_cast<int>(top) + offsetY, image.size.height)];
        return {decode(pixel[0]), decode(pixel[1]), decode(pixel[2])};
    };

    return (((texel(0, 0) * (1 - right)) + (texel(1, 0) * right)) * (1 - bottom)) +
           (((texel(0, 1) * (1 - right)) + (texel(1, 1) * right)) * bottom);
}

} // namespace

auto linearChannels() -> const std::array<float, 256>&
{
    static const auto table = [] -> std::array<float, 256> {
        std::array<float, 256> result{};

        for (auto index = std::size_t{0}; index < result.size(); ++index)
        {
            const auto value = static_cast<float>(index) / 255;
            result[index] =
                value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
        }

        return result;
    }();

    return table;
}

auto textureColor(
    const Scene& scene, std::uint32_t texture, const Vec2& uv, const Vec3& point
) -> Vec3
{
    while (scene.textures[texture].kind == TextureKind::Checker)
    {
        const auto& checker = scene.textures[texture];
        const auto cell = [&](float value) -> int {
            return static_cast<int>(std::floor(value * checker.frequency));
        };
        const auto isOdd = ((cell(point.x) + cell(point.y) + cell(point.z)) & 1) != 0;
        texture = isOdd ? checker.odd : checker.even;
    }

    const auto& leaf = scene.textures[texture];

    switch (leaf.kind)
    {
    case TextureKind::Noise:
        return leaf.color * (0.5F * (1 + noise(point * leaf.frequency)));

    case TextureKind::Turbulence:
        return leaf.color * turbulence(point * leaf.frequency);

    case TextureKind::Marble:
        return leaf.color *
               (0.5F * (1 + std::sin((leaf.frequency * point.z) + (10 * turbulence(point)))));

    case TextureKind::Image: {
        const auto& channels = linearChannels();
        return leaf.color *
               sampleImage(scene.images[leaf.image], uv, [&](std::uint8_t channel) -> float {
                   return channels[channel];
               });
    }

    case TextureKind::Solid:
    case TextureKind::Checker:
        break;
    }

    return leaf.color;
}

auto mappedNormal(
    const Scene& scene, std::uint32_t image, const Vec2& uv
) -> Vec3
{
    return sampleImage(scene.images[image], uv, [](std::uint8_t channel) -> float {
        return (static_cast<float>(channel) * (2.0F / 255)) - 1;
    });
}

auto environmentTexel(
    Extent size, float rotation, const Vec3& direction
) -> std::uint32_t
{
    const auto turn = (std::atan2(-direction.z, direction.x) / (2 * pi)) + 0.5F + (rotation / 360);
    const auto column = (turn - std::floor(turn)) * static_cast<float>(size.width);
    const auto row =
        std::acos(std::clamp(direction.y, -1.0F, 1.0F)) / pi * static_cast<float>(size.height);
    const auto x = std::min(static_cast<int>(column), size.width - 1);
    const auto y = std::min(static_cast<int>(row), size.height - 1);

    return static_cast<std::uint32_t>((y * size.width) + x);
}

auto environmentColor(
    const Environment& environment, const Vec3& direction
) -> Vec3
{
    if (!environment.image)
    {
        return environment.color;
    }

    const auto& image = *environment.image;
    const auto color = image.pixels[environmentTexel(image.size, environment.rotation, direction)];
    const auto showsSun = environment.sun.contains(direction);

    return environment.color * (showsSun ? color + environment.sun.radiance : color);
}

} // namespace raytracer
