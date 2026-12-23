#ifndef RAYTRACER_RENDER_CAUSTICFILM_HPP
#define RAYTRACER_RENDER_CAUSTICFILM_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

struct CausticFilm
{
    struct Half
    {
        std::vector<Vec4> color;
        double paths = 0;
    };
    Half even;
    Half odd;

    CausticFilm() = default;

    explicit CausticFilm(Extent size);

    [[nodiscard]] static auto shotsFor(SampleRange samples) -> SampleRange;

    [[nodiscard]] static auto pathsIn(SampleRange shots, std::size_t tiles) -> double;

    auto count(SampleRange shots, std::size_t tiles) -> void;

    auto addTo(Film& film) const -> void;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_CAUSTICFILM_HPP
