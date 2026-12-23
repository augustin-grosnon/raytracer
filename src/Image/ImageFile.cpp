#include "raytracer/Image/ImageFile.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <stb_image.h>
#include <stb_image_write.h>
#include <string>

namespace raytracer
{

namespace
{

template <typename T> using Decoded = std::unique_ptr<T, decltype(&stbi_image_free)>;

auto extensionOf(
    const std::filesystem::path& path
) -> std::string
{
    auto extension = path.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char letter) -> char {
        return static_cast<char>(std::tolower(letter));
    });
    return extension;
}

auto imageFrom(
    const Decoded<stbi_uc>& data, Extent size
) -> Image<Rgba8>
{
    Image<Rgba8> image(size);
    std::memcpy(image.pixels.data(), data.get(), image.pixels.size() * sizeof(Rgba8));
    return image;
}

} // namespace

auto loadImage(
    const std::filesystem::path& path
) -> Result<Image<Rgba8>>
{
    Extent size;
    auto channels = 0;
    const Decoded<stbi_uc> data(
        stbi_load(path.c_str(), &size.width, &size.height, &channels, 4), stbi_image_free
    );

    if (data == nullptr)
    {
        return std::unexpected(
            Error{std::format("Cannot read image {}: {}", path.string(), stbi_failure_reason())}
        );
    }

    return imageFrom(data, size);
}

auto decodeImage(
    std::span<const std::uint8_t> bytes
) -> Result<Image<Rgba8>>
{
    Extent size;
    auto channels = 0;
    const Decoded<stbi_uc> data(
        stbi_load_from_memory(
            bytes.data(), static_cast<int>(bytes.size()), &size.width, &size.height, &channels, 4
        ),
        stbi_image_free
    );

    if (data == nullptr)
    {
        return std::unexpected(Error{std::format("Cannot read image: {}", stbi_failure_reason())});
    }

    return imageFrom(data, size);
}

auto loadHdrImage(
    const std::filesystem::path& path
) -> Result<Image<Vec3>>
{
    Extent size;
    auto channels = 0;
    const Decoded<float> data(
        stbi_loadf(path.c_str(), &size.width, &size.height, &channels, 3), stbi_image_free
    );

    if (data == nullptr)
    {
        return std::unexpected(
            Error{std::format("Cannot read image {}: {}", path.string(), stbi_failure_reason())}
        );
    }

    Image<Vec3> image(size);
    const std::span values(data.get(), image.pixels.size() * 3);

    for (auto index = std::size_t{0}; index < image.pixels.size(); ++index)
    {
        image.pixels[index] = {values[index * 3], values[(index * 3) + 1], values[(index * 3) + 2]};
    }

    return image;
}

auto isSupportedOutput(
    const std::filesystem::path& path
) -> bool
{
    static constexpr std::array extensions{".png", ".jpg", ".jpeg", ".hdr"};

    return std::ranges::contains(extensions, extensionOf(path));
}

auto saveImage(
    const Image<Vec3>& image, const Display& display, const std::filesystem::path& path
) -> Result<void>
{
    const auto [width, height] = image.size;
    const auto extension = extensionOf(path);
    auto isWritten = 0;

    if (extension == ".hdr")
    {
        isWritten = stbi_write_hdr(path.c_str(), width, height, 3, &image.pixels.front().x);
    }
    else
    {
        const auto encoded = toDisplay(image, display);
        const auto* const bytes = encoded.pixels.front().data();

        const auto stride = width * 4;

        isWritten = extension == ".png"
                        ? stbi_write_png(path.c_str(), width, height, 4, bytes, stride)
                        : stbi_write_jpg(path.c_str(), width, height, 4, bytes, 95);
    }

    if (isWritten == 0)
    {
        return std::unexpected(Error{std::format("Cannot write {}", path.string())});
    }

    return {};
}

} // namespace raytracer
