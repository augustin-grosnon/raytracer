#ifndef RAYTRACER_CPU_CPUDEVICE_HPP
#define RAYTRACER_CPU_CPUDEVICE_HPP

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/CausticFilm.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/LightGrid.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace raytracer
{

class CpuDevice final : public Device
{
public:

    CpuDevice(
        std::shared_ptr<const PreparedScene> scene,
        int threads,
        const Traversal& traversal = supportedTraversals().front()
    );

    [[nodiscard]] static auto processorName() -> std::string;

    [[nodiscard]] auto name() const -> std::string override;

    auto start(const Camera& camera, Extent size) -> void override;

    auto render(std::span<const std::uint32_t> tiles, SampleRange samples) -> void override;

    [[nodiscard]] auto film() -> const Film& override;

private:

    auto renderTile(std::uint32_t tile, SampleRange samples) -> void;

    auto traceCaustics(std::uint32_t tile, SampleRange shots) -> void;

    std::shared_ptr<const PreparedScene> scene_;
    PathTracer tracer_;
    Film film_;
    Film complete_;
    CausticFilm caustics_;
    LightGrid grid_;
    CameraRays camera_;
    std::uint32_t media_ = 0;
    int threads_;
};

} // namespace raytracer

#endif // RAYTRACER_CPU_CPUDEVICE_HPP
