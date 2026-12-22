#ifndef RAYTRACER_APP_OPTIONS_HPP
#define RAYTRACER_APP_OPTIONS_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Render/DeviceFactory.hpp"

#include <filesystem>
#include <optional>
#include <span>

namespace raytracer
{

struct Options
{
    std::filesystem::path scene;
    std::filesystem::path output;
    DeviceOptions device;
    std::optional<int> samples;
    std::optional<int> width;
    std::optional<float> noiseThreshold;
    bool denoise = false;
    bool view = false;
    bool listDevices = false;
    bool help = false;

    [[nodiscard]] static auto parse(std::span<char*> arguments) -> Result<Options>;

    [[nodiscard]] auto outputOf(const std::filesystem::path& file) const -> std::filesystem::path;
};

} // namespace raytracer

#endif // RAYTRACER_APP_OPTIONS_HPP
