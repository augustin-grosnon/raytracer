#include "raytracer/Gpu/GpuDevice.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Gpu/GpuScene.hpp"
#include "raytracer/Gpu/PathTracerSource.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Noise.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <CL/cl.h>
#include <CL/opencl.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto itemsPerTile = std::size_t{Film::tileSize} * Film::tileSize;
constexpr auto sceneBuffers = std::size_t{15};
constexpr auto filmBuffers = std::size_t{4};
constexpr auto intelVendor = 0x8086U;

auto gpuDevices() -> std::vector<cl::Device>
{
    std::vector<cl::Platform> platforms;
    std::vector<cl::Device> result;

    try
    {
        cl::Platform::get(&platforms);
    }
    catch (const cl::Error&)
    {
        return result;
    }

    for (const auto& platform : platforms)
    {
        std::vector<cl::Device> devices;

        try
        {
            platform.getDevices(CL_DEVICE_TYPE_GPU, &devices);
        }
        catch (const cl::Error&)
        {
            continue;
        }

        result.append_range(devices);
    }

    std::ranges::stable_partition(result, [](const cl::Device& device) -> bool {
        return device.getInfo<CL_DEVICE_HOST_UNIFIED_MEMORY>() == CL_FALSE;
    });

    return result;
}

auto programFor(
    const cl::Context& context,
    const cl::Device& device,
    const std::string& code,
    const std::string& options
) -> cl::Program
{
    const auto built = [&](const std::string& extra) -> cl::Program {
        const cl::Program program(context, code);
        program.build(device, (options + extra).c_str());
        return program;
    };

    if (device.getInfo<CL_DEVICE_VENDOR_ID>() != intelVendor)
    {
        return built("");
    }

    try
    {
        // ! Without it, chips that run execution units in pairs hang at random.
        return built(" -igc_opts 'DisableEuFusion=1'");
    }
    catch (const cl::Error&)
    {
        return built("");
    }
}

template <typename Task>
auto withClearErrors(
    const Task& task
) -> void
{
    try
    {
        task();
    }
    catch (const cl::Error& error)
    {
        throw std::runtime_error(
            std::format("The GPU stopped responding ({} {})", error.what(), error.err())
        );
    }
}

} // namespace

struct GpuDevice::State
{
    cl::Device device;
    cl::Context context;
    cl::CommandQueue queue;
    cl::Kernel kernel;
    cl::Buffer camera;
    cl::Buffer tiles;
    std::array<cl::Buffer, sceneBuffers> scene;
    std::array<cl::Buffer, filmBuffers> film;
    double tileSamplesPerSecond = 0;

    explicit State(
        cl::Device chosen
    )
        : device(std::move(chosen))
        , context(device)
        , queue(context, device)
    {
    }

    template <typename Values>
    [[nodiscard]] auto upload(
        const Values& values
    ) const -> cl::Buffer
    {
        const auto bytes = std::as_bytes(std::span(values));

        // ! OpenCL has no empty buffers.
        if (bytes.empty())
        {
            return {context, CL_MEM_READ_ONLY, 16};
        }

        cl::Buffer buffer(context, CL_MEM_READ_ONLY, bytes.size());
        queue.enqueueWriteBuffer(buffer, CL_TRUE, 0, bytes.size(), bytes.data());
        return buffer;
    }
};

auto GpuDevice::names() -> std::vector<std::string>
{
    std::vector<std::string> result;

    for (const auto& device : gpuDevices())
    {
        result.push_back(device.getInfo<CL_DEVICE_NAME>());
    }

    return result;
}

auto GpuDevice::create(
    std::shared_ptr<const PreparedScene> scene
) -> Result<std::unique_ptr<Device>>
{
    try
    {
        return std::unique_ptr<Device>(new GpuDevice(std::move(scene)));
    }
    catch (const cl::BuildError& error)
    {
        const auto log = error.getBuildLog();
        return std::unexpected(
            Error{std::format("GPU program: {}", log.empty() ? error.what() : log.front().second)}
        );
    }
    catch (const cl::Error& error)
    {
        return std::unexpected(Error{std::format("GPU: {} ({})", error.what(), error.err())});
    }
    catch (const std::runtime_error& error)
    {
        return std::unexpected(Error{error.what()});
    }
}

GpuDevice::GpuDevice(
    std::shared_ptr<const PreparedScene> scene
)
    : scene_(std::move(scene))
{
    const auto devices = gpuDevices();

    if (devices.empty())
    {
        throw std::runtime_error("No OpenCL GPU found");
    }

    state_ = std::make_unique<State>(devices.front());

    const auto& source = scene_->scene;
    const auto gpu = GpuScene::from(source);
    const auto environment = source.environment.image
                                 ? std::span<const Vec3>(source.environment.image->pixels)
                                 : std::span<const Vec3>{};

    state_->scene = {
        state_->upload(gpu.nodes),
        state_->upload(gpu.facets),
        state_->upload(gpu.order),
        state_->upload(source.facetAttributes),
        state_->upload(source.shapes),
        state_->upload(source.materials),
        state_->upload(source.textures),
        state_->upload(source.media),
        state_->upload(scene_->lights),
        state_->upload(scene_->lightChoice.entries()),
        state_->upload(scene_->environmentTexels.entries()),
        state_->upload(environment),
        state_->upload(gpu.images),
        state_->upload(gpu.texels),
        state_->upload(std::span(&noiseTable(), 1)),
    };

    std::string code;

    for (const auto part : pathTracerSource)
    {
        code += part;
    }

    const auto program =
        programFor(state_->context, state_->device, code, gpu.buildOptions(*scene_));
    state_->kernel = cl::Kernel(program, "render");

    for (auto index = 0U; index < sceneBuffers; ++index)
    {
        state_->kernel.setArg(index, state_->scene[index]);
    }
}

GpuDevice::~GpuDevice() = default;

auto GpuDevice::name() const -> std::string
{
    return state_->device.getInfo<CL_DEVICE_NAME>();
}

auto GpuDevice::start(
    const Camera& camera, Extent size
) -> void
{
    auto& [device, context, queue, kernel, cameraBuffer, tiles, scene, film, speed] = *state_;
    const auto rays = CameraRays::from(camera, size);

    if (film_.size != size)
    {
        film_ = Film(size);
        tiles = cl::Buffer(
            context, CL_MEM_READ_ONLY, Film::tilesIn(size).area() * sizeof(std::uint32_t)
        );

        for (auto& buffer : film)
        {
            buffer = cl::Buffer(context, CL_MEM_READ_WRITE, size.area() * sizeof(Vec4));
        }
    }

    for (const auto& buffer : film)
    {
        queue.enqueueFillBuffer(buffer, 0.0F, 0, size.area() * sizeof(Vec4));
    }

    cameraBuffer = state_->upload(std::span(&rays, 1));

    auto argument = static_cast<std::uint32_t>(sceneBuffers);
    kernel.setArg(argument++, cameraBuffer);
    kernel.setArg(argument++, tiles);

    for (const auto& buffer : film)
    {
        kernel.setArg(argument++, buffer);
    }

    kernel.setArg(argument++, size.width);
    kernel.setArg(argument++, size.height);
    kernel.setArg(argument++, scene_->mediaAround(camera.position));
    isFilmStale_ = true;
}

auto GpuDevice::render(
    std::span<const std::uint32_t> tiles, SampleRange samples
) -> void
{
    // ! long kernels freeze the desktop, and some drivers stop them.
    constexpr auto longestKernel = 0.05;
    constexpr auto firstArgument = static_cast<std::uint32_t>(sceneBuffers + 2 + filmBuffers + 3);
    using Clock = std::chrono::steady_clock;

    auto& speed = state_->tileSamplesPerSecond;
    const auto end = samples.first + samples.count;

    state_->queue.enqueueWriteBuffer(state_->tiles, CL_TRUE, 0, tiles.size_bytes(), tiles.data());

    for (auto sample = samples.first; sample < end;)
    {
        const auto perSample = static_cast<double>(tiles.size());
        const auto affordable = std::max(speed * longestKernel, 32.0);
        const auto count =
            std::clamp(static_cast<std::uint32_t>(affordable / perSample), 1U, end - sample);
        const auto batch = std::max(static_cast<std::size_t>(affordable / count), std::size_t{1});

        state_->kernel.setArg(firstArgument, sample);
        state_->kernel.setArg(firstArgument + 1, count);

        for (auto first = std::size_t{0}; first < tiles.size(); first += batch)
        {
            const auto size = std::min(batch, tiles.size() - first);
            const auto begin = Clock::now();

            withClearErrors([&] -> void {
                state_->queue.enqueueNDRangeKernel(
                    state_->kernel,
                    cl::NDRange(0, first),
                    cl::NDRange(itemsPerTile, size),
                    cl::NDRange(GpuScene::itemsPerGroup, 1)
                );
                state_->queue.finish();
            });

            const std::chrono::duration<double> elapsed = Clock::now() - begin;
            speed = static_cast<double>(size) * count / std::max(elapsed.count(), 1e-6);
        }

        sample += count;
    }

    isFilmStale_ = true;
}

auto GpuDevice::film() -> const Film&
{
    if (std::exchange(isFilmStale_, false))
    {
        const std::array targets{&film_.color, &film_.evenColor, &film_.albedo, &film_.normal};

        for (auto index = std::size_t{0}; index < filmBuffers; ++index)
        {
            auto& target = *targets[index];
            withClearErrors([&] -> void {
                state_->queue.enqueueReadBuffer(
                    state_->film[index], CL_TRUE, 0, target.size() * sizeof(Vec4), target.data()
                );
            });
        }
    }

    return film_;
}

} // namespace raytracer
