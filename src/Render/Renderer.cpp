#include "raytracer/Render/Renderer.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Denoiser.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/RenderSettings.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto firstCheck = 32U;
constexpr auto pixelsPerTile = static_cast<double>(Film::tileSize * Film::tileSize);

// * error of a tile from its even samples, from Dammertz et al. 2010.
auto noiseOf(
    const Film& film, std::uint32_t tile
) -> float
{
    const auto columns = static_cast<std::uint32_t>(Film::tilesIn(film.size).width);
    const auto left = static_cast<int>(tile % columns) * Film::tileSize;
    const auto top = static_cast<int>(tile / columns) * Film::tileSize;
    const auto right = std::min(left + Film::tileSize, film.size.width);
    const auto bottom = std::min(top + Film::tileSize, film.size.height);
    auto sum = 0.0F;

    for (auto y = top; y < bottom; ++y)
    {
        for (auto x = left; x < right; ++x)
        {
            const auto pixel =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(film.size.width)) +
                static_cast<std::size_t>(x);
            const auto& all = film.color[pixel];
            const auto& even = film.evenColor[pixel];

            if (all.w == 0 || even.w == 0)
            {
                continue;
            }

            const auto difference = std::abs((all.x / all.w) - (even.x / even.w)) +
                                    std::abs((all.y / all.w) - (even.y / even.w)) +
                                    std::abs((all.z / all.w) - (even.z / even.w));
            const auto brightness = (all.x + all.y + all.z) / all.w;
            sum += difference / std::sqrt(std::max(brightness, 1e-2F));
        }
    }

    return sum / static_cast<float>((right - left) * (bottom - top));
}

} // namespace

Renderer::Renderer(
    Device& device, const RenderSettings& settings
)
    : device_(device)
    , settings_(settings)
{
}

auto Renderer::start(
    const Camera& camera, Extent size
) -> void
{
    device_.start(camera, size);
    tiles_.resize(Film::tilesIn(size).area());
    std::ranges::iota(tiles_, 0U);
    tileCount_ = tiles_.size();
    samples_ = 0;
    nextCheck_ = firstCheck;
}

auto Renderer::advance(
    std::chrono::duration<double> budget
) -> void
{
    if (isDone())
    {
        return;
    }

    const auto remaining = static_cast<std::uint32_t>(settings_.samples) - samples_;
    const auto perPass = static_cast<double>(tiles_.size()) * pixelsPerTile;
    const auto affordable = std::clamp(samplesPerSecond_ * budget.count() / perPass, 1.0, 1e6);
    auto count = std::min(static_cast<std::uint32_t>(affordable), remaining);

    if (settings_.noiseThreshold > 0)
    {
        count = std::min(count, nextCheck_ - samples_);
    }

    const auto begin = std::chrono::steady_clock::now();
    device_.render(tiles_, {.first = samples_, .count = count});
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - begin;

    samplesPerSecond_ = perPass * count / std::max(elapsed.count(), 1e-6);
    samples_ += count;

    if (settings_.noiseThreshold > 0 && samples_ == nextCheck_)
    {
        retireCleanTiles();
        nextCheck_ += std::max(firstCheck / 2, nextCheck_ / 4);
    }
}

auto Renderer::retireCleanTiles() -> void
{
    const auto& film = device_.film();

    std::erase_if(tiles_, [&](std::uint32_t tile) -> bool {
        return noiseOf(film, tile) < settings_.noiseThreshold;
    });
}

auto Renderer::isDone() const -> bool
{
    return tiles_.empty() || std::cmp_greater_equal(samples_, settings_.samples);
}

auto Renderer::progress() const -> double
{
    const auto active = static_cast<double>(tiles_.size()) / static_cast<double>(tileCount_);
    const auto done = static_cast<double>(samples_) / settings_.samples;

    return (1 - active) + (active * done);
}

auto Renderer::samples() const -> std::uint32_t
{
    return samples_;
}

auto Renderer::samplesPerSecond() const -> double
{
    return samplesPerSecond_;
}

auto Renderer::image() const -> Image<Vec3>
{
    const auto& film = device_.film();

    return settings_.denoise ? denoise(film) : film.average();
}

} // namespace raytracer
