#ifndef RAYTRACER_RENDER_FALLBACKDEVICE_HPP
#define RAYTRACER_RENDER_FALLBACKDEVICE_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace raytracer
{

class FallbackDevice final : public Device
{
public:

    using Create = std::function<std::unique_ptr<Device>()>;

    FallbackDevice(std::unique_ptr<Device> preferred, Create createSpare);

    [[nodiscard]] auto name() const -> std::string override;

    auto start(const Camera& camera, Extent size) -> void override;

    auto render(std::span<const std::uint32_t> tiles, SampleRange samples) -> void override;

    [[nodiscard]] auto film() -> const Film& override;

private:

    struct Pass
    {
        std::vector<std::uint32_t> tiles;
        SampleRange samples;
    };

    template <typename Action> auto attempt(const Action& action) -> void;

    auto replaceDevice() -> void;

    std::unique_ptr<Device> device_;
    Create createSpare_;
    Camera camera_;
    Extent size_;
    std::vector<Pass> passes_;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_FALLBACKDEVICE_HPP
