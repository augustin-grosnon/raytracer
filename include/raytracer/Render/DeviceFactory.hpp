#ifndef RAYTRACER_RENDER_DEVICEFACTORY_HPP
#define RAYTRACER_RENDER_DEVICEFACTORY_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace raytracer
{

enum class DeviceKind : std::uint8_t
{
    Automatic,
    Cpu,
    Gpu
};

struct DeviceOptions
{
    DeviceKind kind = DeviceKind::Automatic;
    int threads = 0;
    float longestKernel = 0.05F;
};

[[nodiscard]] auto
createDevice(std::shared_ptr<const PreparedScene> scene, const DeviceOptions& options)
    -> Result<std::unique_ptr<Device>>;

[[nodiscard]] auto deviceNames() -> std::vector<std::string>;

} // namespace raytracer

#endif // RAYTRACER_RENDER_DEVICEFACTORY_HPP
