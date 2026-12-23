#ifndef RAYTRACER_IMAGE_IMAGEFILE_HPP
#define RAYTRACER_IMAGE_IMAGEFILE_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cstdint>
#include <filesystem>
#include <span>

namespace raytracer
{

[[nodiscard]] auto loadImage(const std::filesystem::path& path) -> Result<Image<Rgba8>>;

[[nodiscard]] auto decodeImage(std::span<const std::uint8_t> bytes) -> Result<Image<Rgba8>>;

[[nodiscard]] auto loadHdrImage(const std::filesystem::path& path) -> Result<Image<Vec3>>;

[[nodiscard]] auto
saveImage(const Image<Vec3>& image, const Display& display, const std::filesystem::path& path)
    -> Result<void>;

[[nodiscard]] auto isSupportedOutput(const std::filesystem::path& path) -> bool;

} // namespace raytracer

#endif // RAYTRACER_IMAGE_IMAGEFILE_HPP
