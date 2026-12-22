#ifndef RAYTRACER_RENDER_RENDERER_HPP
#define RAYTRACER_RENDER_RENDERER_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/RenderSettings.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

class Renderer
{
public:

    Renderer(Device& device, const RenderSettings& settings);

    auto start(const Camera& camera, Extent size) -> void;

    auto advance(std::chrono::duration<double> budget) -> void;

    [[nodiscard]] auto isDone() const -> bool;

    [[nodiscard]] auto progress() const -> double;

    [[nodiscard]] auto samples() const -> std::uint32_t;

    [[nodiscard]] auto samplesPerSecond() const -> double;

    [[nodiscard]] auto image() const -> Image<Vec3>;

private:

    auto retireCleanTiles() -> void;

    Device& device_;
    RenderSettings settings_;
    std::vector<std::uint32_t> tiles_;
    std::size_t tileCount_ = 0;
    std::uint32_t samples_ = 0;
    std::uint32_t nextCheck_ = 0;
    double samplesPerSecond_ = 0;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_RENDERER_HPP
