#ifndef RAYTRACER_RENDER_DEVICE_HPP
#define RAYTRACER_RENDER_DEVICE_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace raytracer
{

struct SampleRange
{
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

class Device
{
public:

    Device() = default;

    Device(const Device&) = delete;

    Device(Device&&) = delete;

    auto operator=(const Device&) -> Device& = delete;

    auto operator=(Device&&) -> Device& = delete;

    virtual ~Device() = default;

    [[nodiscard]] virtual auto name() const -> std::string = 0;

    virtual auto start(const Camera& camera, Extent size) -> void = 0;

    virtual auto render(std::span<const std::uint32_t> tiles, SampleRange samples) -> void = 0;

    [[nodiscard]] virtual auto film() -> const Film& = 0;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_DEVICE_HPP
