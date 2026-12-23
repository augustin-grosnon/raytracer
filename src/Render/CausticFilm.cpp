#include "raytracer/Render/CausticFilm.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto samplesPerShot = std::uint32_t{8};

auto add(
    Vec4& pixel, const Vec4& light, double paths
) -> void
{
    if (paths > 0)
    {
        const auto scale = pixel.w / static_cast<float>(paths);
        pixel.x += light.x * scale;
        pixel.y += light.y * scale;
        pixel.z += light.z * scale;
    }
}

} // namespace

CausticFilm::CausticFilm(
    Extent size
)
    : even{.color = std::vector<Vec4>(size.area())}
    , odd{.color = std::vector<Vec4>(size.area())}
{
}

auto CausticFilm::shotsFor(
    SampleRange samples
) -> SampleRange
{
    const auto shotsBefore = [](std::uint32_t sample) -> std::uint32_t {
        return (sample + samplesPerShot - 1) / samplesPerShot;
    };
    const auto first = shotsBefore(samples.first);

    return {.first = first, .count = shotsBefore(samples.first + samples.count) - first};
}

auto CausticFilm::pathsIn(
    SampleRange shots, std::size_t tiles
) -> double
{
    return static_cast<double>(tiles * Film::tileSize * Film::tileSize) * shots.count;
}

auto CausticFilm::count(
    SampleRange shots, std::size_t tiles
) -> void
{
    const auto perShot = static_cast<double>(tiles * Film::tileSize * Film::tileSize);
    const auto evenShots = (shots.count + 1 - (shots.first % 2)) / 2;

    even.paths += perShot * evenShots;
    odd.paths += perShot * (shots.count - evenShots);
}

auto CausticFilm::addTo(
    Film& film
) const -> void
{
    const auto paths = even.paths + odd.paths;

    for (auto pixel = std::size_t{0}; pixel < film.color.size(); ++pixel)
    {
        add(film.color[pixel], even.color[pixel], paths);
        add(film.color[pixel], odd.color[pixel], paths);
        add(film.evenColor[pixel], even.color[pixel], even.paths);
    }
}

} // namespace raytracer
