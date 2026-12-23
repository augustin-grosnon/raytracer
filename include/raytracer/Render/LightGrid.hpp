#ifndef RAYTRACER_RENDER_LIGHTGRID_HPP
#define RAYTRACER_RENDER_LIGHTGRID_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

// ! src/Gpu/Kernel/LightGrid.cl does the same on the GPU.
class LightGrid
{
public:

    struct Cell
    {
        std::uint32_t key = 0;
        Vec3 light;
    };

    LightGrid() = default;

    LightGrid(const CameraRays& camera, Extent size);

    [[nodiscard]] static auto fineCellsFor(Extent size) -> std::size_t;

    [[nodiscard]] static auto cellsFor(Extent size) -> std::size_t;

    [[nodiscard]] static auto pixelAngle(const CameraRays& camera) -> float;

    auto addToSurface(const Vec3& point, const Vec3& normal, const Vec3& light, Sampler& sampler)
        -> void;

    // * `light` is divided by the density of the fog.
    auto addToFog(const Vec3& point, const Vec3& light, Sampler& sampler) -> void;

    auto count(double paths) -> void;

    [[nodiscard]] auto onSurface(const Vec3& point, const Vec3& normal, Sampler& sampler) const
        -> Vec3;

    [[nodiscard]] auto inFog(const Vec3& point, Sampler& sampler) const -> Vec3;

private:

    struct Level
    {
        int index = 0;
        float size = 1;
        float share = 1;
    };

    struct Part
    {
        std::size_t first = 0;
        std::size_t mask = 0;
    };

    [[nodiscard]] auto levelAt(const Vec3& point, float random) const -> Level;

    [[nodiscard]] static auto
    hashOf(const Vec3& point, const Vec3& size, int level, std::uint32_t side) -> std::uint32_t;

    [[nodiscard]] static auto keyOf(std::uint32_t hash) -> std::uint32_t;

    // ! the coarse part has only the light without room in the fine part, so reads add both.
    [[nodiscard]] auto part(bool isCoarse) const -> Part;

    auto add(std::uint32_t hash, const Vec3& light, bool isCoarse) -> bool;

    [[nodiscard]] auto find(std::uint32_t hash, bool isCoarse) const -> Vec3;

    std::vector<Cell> cells_;
    std::size_t fineCells_ = 0;
    Vec3 eye_;
    float pixelAngle_ = 0;
    double paths_ = 0;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_LIGHTGRID_HPP
