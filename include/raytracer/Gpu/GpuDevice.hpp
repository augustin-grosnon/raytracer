#ifndef RAYTRACER_GPU_GPUDEVICE_HPP
#define RAYTRACER_GPU_GPUDEVICE_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/CausticFilm.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace raytracer
{

class GpuDevice final : public Device
{
public:

    [[nodiscard]] static auto names() -> std::vector<std::string>;

    // * shorter kernels give the screen more chances to update.
    [[nodiscard]] static auto
    create(std::shared_ptr<const PreparedScene> scene, float longestKernel)
        -> Result<std::unique_ptr<Device>>;

    GpuDevice(const GpuDevice&) = delete;

    GpuDevice(GpuDevice&&) = delete;

    auto operator=(const GpuDevice&) -> GpuDevice& = delete;

    auto operator=(GpuDevice&&) -> GpuDevice& = delete;

    ~GpuDevice() override;

    [[nodiscard]] auto name() const -> std::string override;

    auto start(const Camera& camera, Extent size) -> void override;

    auto render(std::span<const std::uint32_t> tiles, SampleRange samples) -> void override;

    [[nodiscard]] auto film() -> const Film& override;

private:

    struct State;

    GpuDevice(std::shared_ptr<const PreparedScene> scene, float longestKernel);

    [[nodiscard]] auto hasCaustics() const -> bool;

    std::shared_ptr<const PreparedScene> scene_;
    std::unique_ptr<State> state_;
    Film film_;
    CausticFilm caustics_;
    bool isFilmStale_ = false;
};

} // namespace raytracer

#endif // RAYTRACER_GPU_GPUDEVICE_HPP
