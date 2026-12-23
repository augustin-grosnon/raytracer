#include "raytracer/Render/DeviceFactory.hpp"

#include "raytracer/Cpu/CpuDevice.hpp"
#include "raytracer/Error.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#ifdef RAYTRACER_HAS_OPENCL
#include "raytracer/Gpu/GpuDevice.hpp"
#include "raytracer/Render/FallbackDevice.hpp"
#endif

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace raytracer
{

auto createDevice(
    std::shared_ptr<const PreparedScene> scene, const DeviceOptions& options
) -> Result<std::unique_ptr<Device>>
{
    if (options.kind != DeviceKind::Cpu)
    {
#ifdef RAYTRACER_HAS_OPENCL
        auto gpu = GpuDevice::create(scene, options.longestKernel);

        if (options.kind == DeviceKind::Gpu)
        {
            return gpu;
        }

        if (gpu)
        {
            return std::make_unique<FallbackDevice>(
                *std::move(gpu), [scene, threads = options.threads] -> std::unique_ptr<Device> {
                    return std::make_unique<CpuDevice>(scene, threads);
                }
            );
        }
#else
        if (options.kind == DeviceKind::Gpu)
        {
            return std::unexpected(Error{"This build has no GPU support"});
        }
#endif
    }

    return std::make_unique<CpuDevice>(std::move(scene), options.threads);
}

auto deviceNames() -> std::vector<std::string>
{
    std::vector<std::string> names;

#ifdef RAYTRACER_HAS_OPENCL
    names = GpuDevice::names();
#endif

    names.push_back(CpuDevice::processorName());
    return names;
}

} // namespace raytracer
