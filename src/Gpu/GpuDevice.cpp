#include "raytracer/Gpu/GpuDevice.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Gpu/GpuScene.hpp"
#include "raytracer/Gpu/PathTracerSource.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/CausticFilm.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/LightGrid.hpp"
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
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace raytracer
{

namespace
{

constexpr auto itemsPerTile = std::size_t{Film::tileSize} * Film::tileSize;
constexpr auto sceneBuffers = std::size_t{18};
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

class Programs
{
public:

    struct Entry
    {
        cl::Context context;
        cl::Program program;
    };

    [[nodiscard]] auto find(
        const cl::Device& device, const std::string& options
    ) -> Entry
    {
        const auto context = contextOf(device);
        const auto key = std::pair{device(), options};

        {
            const std::scoped_lock lock(mutex_);

            if (const auto known = programs_.find(key); known != programs_.end())
            {
                return {.context = context, .program = known->second};
            }
        }

        std::string code;

        for (const auto part : pathTracerSource)
        {
            code += part;
        }

        const auto program = programFor(context, device, code, options);

#ifdef __GLIBC__
        // ! the compiler leaves about 200 MB of free memory that glibc would keep.
        malloc_trim(0);
#endif

        const std::scoped_lock lock(mutex_);
        return {.context = context, .program = programs_.try_emplace(key, program).first->second};
    }

private:

    [[nodiscard]] auto contextOf(
        const cl::Device& device
    ) -> cl::Context
    {
        const std::scoped_lock lock(mutex_);
        const auto known = contexts_.find(device());
        return known != contexts_.end()
                   ? known->second
                   : contexts_.emplace(device(), cl::Context(device)).first->second;
    }

    std::mutex mutex_;
    std::map<cl_device_id, cl::Context> contexts_;
    std::map<std::pair<cl_device_id, std::string>, cl::Program> programs_;
};

auto programs() -> Programs&
{
    static Programs instance;
    return instance;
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
    struct Pass
    {
        cl::Kernel kernel;
        std::uint32_t rangeArgument = 0;
        double tileSamplesPerSecond = 0;
    };

    cl::Device device;
    cl::Context context;
    cl::CommandQueue queue;
    Pass paths;
    Pass caustics;
    cl::Buffer camera;
    cl::Buffer tiles;
    std::array<cl::Buffer, sceneBuffers> scene;
    cl::Buffer causticTargets;
    std::array<cl::Buffer, filmBuffers> film;
    std::array<cl::Buffer, 2> causticFilm;
    cl::Buffer grid;
    std::uint32_t gridScaleArgument = 0;
    double longestKernel;

    State(
        cl::Device chosen, cl::Context shared, float longest
    )
        : device(std::move(chosen))
        , context(std::move(shared))
        , queue(context, device)
        , longestKernel(longest)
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

    auto load(
        Pass& pass, const cl::Program& program, const char* name
    ) const -> void
    {
        pass.kernel = cl::Kernel(program, name);

        for (auto index = 0U; index < sceneBuffers; ++index)
        {
            pass.kernel.setArg(index, scene[index]);
        }
    }

    template <typename... Arguments>
    static auto prepare(
        Pass& pass, const Arguments&... arguments
    ) -> void
    {
        pass.rangeArgument = sceneBuffers;
        append(pass, arguments...);
    }

    template <typename... Arguments>
    static auto append(
        Pass& pass, const Arguments&... arguments
    ) -> void
    {
        (pass.kernel.setArg(pass.rangeArgument++, arguments), ...);
    }

    auto run(
        Pass& pass, std::size_t tileCount, SampleRange samples
    ) const -> void
    {
        using Clock = std::chrono::steady_clock;

        auto& [kernel, rangeArgument, speed] = pass;
        const auto end = samples.first + samples.count;

        for (auto sample = samples.first; sample < end;)
        {
            const auto perSample = static_cast<double>(tileCount);
            const auto affordable = std::max(speed * longestKernel, 32.0);
            const auto count =
                std::clamp(static_cast<std::uint32_t>(affordable / perSample), 1U, end - sample);
            const auto batch =
                std::max(static_cast<std::size_t>(affordable / count), std::size_t{1});

            kernel.setArg(rangeArgument, sample);
            kernel.setArg(rangeArgument + 1, count);

            for (auto first = std::size_t{0}; first < tileCount; first += batch)
            {
                const auto size = std::min(batch, tileCount - first);
                const auto begin = Clock::now();

                withClearErrors([&] -> void {
                    queue.enqueueNDRangeKernel(
                        kernel,
                        cl::NDRange(0, first),
                        cl::NDRange(itemsPerTile, size),
                        cl::NDRange(GpuScene::itemsPerGroup, 1)
                    );
                    queue.finish();
                });

                const std::chrono::duration<double> elapsed = Clock::now() - begin;
                speed = static_cast<double>(size) * count / std::max(elapsed.count(), 1e-6);
            }

            sample += count;
        }
    }

    auto read(
        const cl::Buffer& buffer, std::vector<Vec4>& target
    ) const -> void
    {
        withClearErrors([&] -> void {
            queue.enqueueReadBuffer(
                buffer, CL_TRUE, 0, target.size() * sizeof(Vec4), target.data()
            );
        });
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
    std::shared_ptr<const PreparedScene> scene, float longestKernel
) -> Result<std::unique_ptr<Device>>
{
    try
    {
        return std::unique_ptr<Device>(new GpuDevice(std::move(scene), longestKernel));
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
    std::shared_ptr<const PreparedScene> scene, float longestKernel
)
    : scene_(std::move(scene))
{
    const auto devices = gpuDevices();

    if (devices.empty())
    {
        throw std::runtime_error("No OpenCL GPU found");
    }

    const auto& source = scene_->scene;
    const auto gpu = GpuScene::from(source);
    const auto [context, program] = programs().find(devices.front(), gpu.buildOptions(*scene_));
    state_ = std::make_unique<State>(devices.front(), context, longestKernel);

    const auto environment = source.environment.image
                                 ? std::span<const Vec3>(source.environment.image->pixels)
                                 : std::span<const Vec3>{};

    const auto surroundings = GpuSurroundings::from(*scene_);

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
        state_->upload(scene_->lightTree.nodes),
        state_->upload(scene_->lightTree.choices),
        state_->upload(scene_->lightChoice.entries()),
        state_->upload(scene_->environmentTexels.entries()),
        state_->upload(environment),
        state_->upload(std::span(&surroundings, 1)),
        state_->upload(gpu.images),
        state_->upload(gpu.texels),
        state_->upload(std::span(&noiseTable(), 1)),
    };

    state_->load(state_->paths, program, "render");

    if (hasCaustics())
    {
        state_->load(state_->caustics, program, "trace_caustics");
        state_->causticTargets = state_->upload(scene_->causticTargets);
    }
}

GpuDevice::~GpuDevice() = default;

auto GpuDevice::name() const -> std::string
{
    return state_->device.getInfo<CL_DEVICE_NAME>();
}

auto GpuDevice::hasCaustics() const -> bool
{
    return !scene_->causticTargets.empty();
}

auto GpuDevice::start(
    const Camera& camera, Extent size
) -> void
{
    auto& state = *state_;
    const auto rays = CameraRays::from(camera, size);
    const auto bytes = size.area() * sizeof(Vec4);

    if (film_.size != size)
    {
        film_ = Film(size);
        state.tiles = cl::Buffer(
            state.context, CL_MEM_READ_ONLY, Film::tilesIn(size).area() * sizeof(std::uint32_t)
        );

        for (auto& buffer : state.film)
        {
            buffer = cl::Buffer(state.context, CL_MEM_READ_WRITE, bytes);
        }

        if (hasCaustics())
        {
            for (auto& buffer : state.causticFilm)
            {
                buffer = cl::Buffer(state.context, CL_MEM_READ_WRITE, bytes);
            }

            state.grid = cl::Buffer(
                state.context,
                CL_MEM_READ_WRITE,
                LightGrid::cellsFor(size) * sizeof(LightGrid::Cell)
            );
        }
    }

    for (const auto& buffer : state.film)
    {
        state.queue.enqueueFillBuffer(buffer, 0.0F, 0, bytes);
    }

    state.camera = state.upload(std::span(&rays, 1));

    const auto& [color, even, albedo, normal] = state.film;
    State::prepare(
        state.paths,
        state.camera,
        state.tiles,
        color,
        even,
        albedo,
        normal,
        size.width,
        size.height,
        scene_->mediaAround(camera.start())
    );

    if (hasCaustics())
    {
        const auto cells = LightGrid::cellsFor(size);
        const auto mask = static_cast<std::uint32_t>(LightGrid::fineCellsFor(size) - 1);
        const auto pixelAngle = LightGrid::pixelAngle(rays);
        caustics_ = CausticFilm(size);
        state.queue.enqueueFillBuffer(state.grid, 0U, 0, cells * sizeof(LightGrid::Cell));
        State::append(state.paths, state.grid, mask, pixelAngle, 0.0F);
        state.gridScaleArgument = state.paths.rangeArgument - 1;

        for (const auto& buffer : state.causticFilm)
        {
            state.queue.enqueueFillBuffer(buffer, 0.0F, 0, bytes);
        }

        State::prepare(
            state.caustics,
            state.causticTargets,
            state.camera,
            state.tiles,
            state.causticFilm[0],
            state.causticFilm[1],
            size.width,
            size.height,
            state.grid,
            mask,
            pixelAngle
        );
    }

    isFilmStale_ = true;
}

auto GpuDevice::render(
    std::span<const std::uint32_t> tiles, SampleRange samples
) -> void
{
    state_->queue.enqueueWriteBuffer(state_->tiles, CL_TRUE, 0, tiles.size_bytes(), tiles.data());

    if (hasCaustics())
    {
        const auto shots = CausticFilm::shotsFor(samples);
        state_->run(state_->caustics, tiles.size(), shots);
        caustics_.count(shots, tiles.size());
        state_->paths.kernel.setArg(
            state_->gridScaleArgument,
            static_cast<float>(1 / (caustics_.even.paths + caustics_.odd.paths))
        );
    }

    state_->run(state_->paths, tiles.size(), samples);

    isFilmStale_ = true;
}

auto GpuDevice::film() -> const Film&
{
    if (std::exchange(isFilmStale_, false))
    {
        state_->read(state_->film[0], film_.color);
        state_->read(state_->film[1], film_.evenColor);
        state_->read(state_->film[2], film_.albedo);
        state_->read(state_->film[3], film_.normal);

        if (hasCaustics())
        {
            state_->read(state_->causticFilm[0], caustics_.even.color);
            state_->read(state_->causticFilm[1], caustics_.odd.color);
            caustics_.addTo(film_);
        }
    }

    return film_;
}

} // namespace raytracer
