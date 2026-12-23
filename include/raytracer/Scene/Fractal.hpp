#ifndef RAYTRACER_SCENE_FRACTAL_HPP
#define RAYTRACER_SCENE_FRACTAL_HPP

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeSurface.hpp"

#include <array>

namespace raytracer
{

// ! src/Gpu/Kernel/Fractals.cl does the same on the GPU.

class MengerSponge
{
public:

    static constexpr auto mostLevels = 5;

    explicit MengerSponge(int levels);

    [[nodiscard]] auto intersect(const Ray& ray) const -> float;

    [[nodiscard]] auto contains(const Vec3& point) const -> bool;

    [[nodiscard]] auto surfaceAt(const Vec3& point) const -> ShapeSurface;

private:

    struct Cell
    {
        Vec3 lower;
        float size = 1;
        bool isSolid = true;
    };

    [[nodiscard]] auto cellAt(const Vec3& place) const -> Cell;

    int levels_;
    float cellsPerSide_;
};

class SierpinskiPyramid
{
public:

    static constexpr auto mostLevels = 8;
    static constexpr std::array corners{
        Vec3{1, 1, 1}, Vec3{1, -1, -1}, Vec3{-1, 1, -1}, Vec3{-1, -1, 1}};

    explicit SierpinskiPyramid(int levels);

    [[nodiscard]] auto intersect(const Ray& ray) const -> float;

    [[nodiscard]] auto contains(const Vec3& point) const -> bool;

    [[nodiscard]] auto surfaceAt(const Vec3& point) const -> ShapeSurface;

private:

    using Shares = std::array<float, 4>;

    struct Cell
    {
        Shares lower{};
        float size = 1;
        bool isSolid = true;
    };

    [[nodiscard]] static auto sharesOf(const Vec3& point) -> Shares;

    [[nodiscard]] auto cellAt(const Shares& shares) const -> Cell;

    [[nodiscard]] auto isSolidAt(const Shares& shares) const -> bool;

    int levels_;
    float cellsPerSide_;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_FRACTAL_HPP
