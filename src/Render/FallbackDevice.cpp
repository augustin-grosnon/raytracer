#include "raytracer/Render/FallbackDevice.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>

namespace raytracer
{

FallbackDevice::FallbackDevice(
    std::unique_ptr<Device> preferred, Create createSpare
)
    : device_(std::move(preferred))
    , createSpare_(std::move(createSpare))
{
}

template <typename Action>
auto FallbackDevice::attempt(
    const Action& action
) -> void
{
    try
    {
        action();
    }
    catch (const std::exception&)
    {
        if (!createSpare_)
        {
            throw;
        }

        replaceDevice();
    }
}

auto FallbackDevice::name() const -> std::string
{
    return createSpare_ ? device_->name()
                        : std::format("{} (the GPU stopped responding)", device_->name());
}

auto FallbackDevice::start(
    const Camera& camera, Extent size
) -> void
{
    camera_ = camera;
    size_ = size;
    passes_.clear();

    attempt([&] -> void { device_->start(camera, size); });
}

auto FallbackDevice::render(
    std::span<const std::uint32_t> tiles, SampleRange samples
) -> void
{
    if (createSpare_)
    {
        passes_.push_back({.tiles = {tiles.begin(), tiles.end()}, .samples = samples});
    }

    attempt([&] -> void { device_->render(tiles, samples); });
}

auto FallbackDevice::film() -> const Film&
{
    const Film* film = nullptr;
    attempt([&] -> void { film = &device_->film(); });
    return film != nullptr ? *film : device_->film();
}

auto FallbackDevice::replaceDevice() -> void
{
    device_ = std::exchange(createSpare_, nullptr)();
    device_->start(camera_, size_);

    for (const auto& [tiles, samples] : std::exchange(passes_, {}))
    {
        device_->render(tiles, samples);
    }
}

} // namespace raytracer
