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

// * light that lamps send through glass and off mirrors. Any lamp path can reach any pixel,
// * so it is divided by the number of paths of the whole image.
struct CausticFilm
{
    struct Half
    {
        std::vector<Vec4> color;
        double paths = 0;
    };

    // * the halves separate the noise in the same way as Film::evenColor.
    Half even;
    Half odd;

    CausticFilm() = default;

    explicit CausticFilm(Extent size);

    // * lamp paths are so much less noisy that one is enough for several camera paths.
    [[nodiscard]] static auto shotsFor(SampleRange samples) -> SampleRange;

    auto count(SampleRange shots, std::size_t tiles) -> void;

    auto addTo(Film& film) const -> void;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_CAUSTICFILM_HPP
