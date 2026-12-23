#include "raytracer/Render/LightGrid.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace raytracer
{

namespace
{

constexpr auto probes = 8U;
constexpr auto cellDepth = 16.0F;
constexpr auto fogSide = 6U;
constexpr auto fogLevels = 1;
constexpr auto coarseLevels = 3;
constexpr auto coarseShare = 4U;

struct Side
{
    std::uint32_t index = 0;
    Vec3 cell;
    float slope = 1;
};

auto sideOf(
    const Vec3& normal
) -> Side
{
    const std::array sizes{std::abs(normal.x), std::abs(normal.y), std::abs(normal.z)};

    if (sizes[0] > sizes[1] && sizes[0] > sizes[2])
    {
        return {.index = normal.x > 0 ? 0U : 1U, .cell = {cellDepth, 1, 1}, .slope = sizes[0]};
    }

    if (sizes[1] > sizes[2])
    {
        return {.index = normal.y > 0 ? 2U : 3U, .cell = {1, cellDepth, 1}, .slope = sizes[1]};
    }

    return {.index = normal.z > 0 ? 4U : 5U, .cell = {1, 1, cellDepth}, .slope = sizes[2]};
}

auto shiftIn(
    const Vec3& cell, float size, const Vec2& random
) -> Vec3
{
    const auto a = (random.x - 0.5F) * size;
    const auto b = (random.y - 0.5F) * size;

    if (cell.x > 1)
    {
        return {0, a, b};
    }

    return cell.y > 1 ? Vec3{a, 0, b} : Vec3{a, b, 0};
}

} // namespace

LightGrid::LightGrid(
    const CameraRays& camera, Extent size
)
    : cells_(cellsFor(size))
    , fineCells_(fineCellsFor(size))
    , eye_(camera.origin)
    , pixelAngle_(pixelAngle(camera))
{
}

auto LightGrid::cellsFor(
    Extent size
) -> std::size_t
{
    const auto fine = fineCellsFor(size);
    return fine + (fine / coarseShare);
}

auto LightGrid::fineCellsFor(
    Extent size
) -> std::size_t
{
    return std::bit_ceil(std::clamp(size.area() * 4, std::size_t{1} << 20U, std::size_t{1} << 22U));
}

auto LightGrid::pixelAngle(
    const CameraRays& camera
) -> float
{
    const auto forward = normalize(cross(camera.stepX, camera.stepY));
    return std::sqrt(dot(camera.stepX, camera.stepX)) / std::abs(dot(camera.corner, forward));
}

auto LightGrid::levelAt(
    const Vec3& point, float random
) const -> Level
{
    const auto offset = point - eye_;
    const auto footprint = std::max(std::sqrt(dot(offset, offset)) * pixelAngle_, 1e-6F);
    const auto exact = std::log2(footprint);
    const auto below = std::floor(exact);
    const auto part = exact - below;
    const auto isAbove = random < part;
    const auto level = static_cast<int>(below) + (isAbove ? 1 : 0);

    return {
        .index = level,
        .size = std::ldexp(1.0F, level),
        .share = isAbove ? part : 1 - part,
    };
}

auto LightGrid::hashOf(
    const Vec3& point, const Vec3& size, int level, std::uint32_t side
) -> std::uint32_t
{
    // ! without a shift, a floor at a round height would sit on the limit between two cells.
    constexpr auto shift = 0.381966F;
    const auto placeOf = [](float position, float length) -> std::uint32_t {
        return static_cast<std::uint32_t>(
            static_cast<std::int32_t>(std::floor((position / length) + shift))
        );
    };
    auto hash = mixBits((static_cast<std::uint32_t>(level + 64) * 8) + side + 1);
    hash = mixBits(combineBits(hash, placeOf(point.x, size.x)));
    hash = mixBits(combineBits(hash, placeOf(point.y, size.y)));
    return mixBits(combineBits(hash, placeOf(point.z, size.z)));
}

auto LightGrid::keyOf(
    std::uint32_t hash
) -> std::uint32_t
{
    return hash | 1U;
}

auto LightGrid::part(
    bool isCoarse
) const -> Part
{
    return isCoarse ? Part{.first = fineCells_, .mask = (fineCells_ / coarseShare) - 1}
                    : Part{.first = 0, .mask = fineCells_ - 1};
}

auto LightGrid::add(
    std::uint32_t hash, const Vec3& light, bool isCoarse
) -> bool
{
    if (!std::isfinite(light.x + light.y + light.z))
    {
        return true;
    }

    const auto key = keyOf(hash);
    const auto [first, mask] = part(isCoarse);

    for (auto probe = 0U; probe < probes; ++probe)
    {
        auto& cell = cells_[first + ((mixBits(hash) + probe) & mask)];
        auto found = std::uint32_t{0};

        if (std::atomic_ref(cell.key).compare_exchange_strong(
                found, key, std::memory_order_relaxed
            ) ||
            found == key)
        {
            std::atomic_ref(cell.light.x).fetch_add(light.x, std::memory_order_relaxed);
            std::atomic_ref(cell.light.y).fetch_add(light.y, std::memory_order_relaxed);
            std::atomic_ref(cell.light.z).fetch_add(light.z, std::memory_order_relaxed);
            return true;
        }
    }

    return false;
}

auto LightGrid::find(
    std::uint32_t hash, bool isCoarse
) const -> Vec3
{
    const auto key = keyOf(hash);
    const auto [first, mask] = part(isCoarse);

    for (auto probe = 0U; probe < probes; ++probe)
    {
        const auto& cell = cells_[first + ((mixBits(hash) + probe) & mask)];

        if (cell.key == key)
        {
            return cell.light * static_cast<float>(1 / paths_);
        }

        if (cell.key == 0)
        {
            break;
        }
    }

    return {};
}

auto LightGrid::addToSurface(
    const Vec3& point, const Vec3& normal, const Vec3& light, Sampler& sampler
) -> void
{
    const auto [level, fine, share] = levelAt(point, sampler.nextIndependent());
    const auto side = sideOf(normal);

    for (const auto isCoarse : {false, true})
    {
        const auto size = isCoarse ? std::ldexp(fine, coarseLevels) : fine;
        const auto hash = hashOf(point, side.cell * size, level, side.index);

        if (add(hash, light * (side.slope / (size * size * share)), isCoarse))
        {
            return;
        }
    }
}

auto LightGrid::addToFog(
    const Vec3& point, const Vec3& light, Sampler& sampler
) -> void
{
    const auto [level, small, share] = levelAt(point, sampler.nextIndependent());

    for (const auto isCoarse : {false, true})
    {
        const auto size = std::ldexp(small, fogLevels + (isCoarse ? coarseLevels : 0));
        const auto hash = hashOf(point, Vec3{size}, level, fogSide);

        if (add(hash, light / (size * size * size * share), isCoarse))
        {
            return;
        }
    }
}

auto LightGrid::count(
    double paths
) -> void
{
    paths_ += paths;
}

auto LightGrid::onSurface(
    const Vec3& point, const Vec3& normal, Sampler& sampler
) const -> Vec3
{
    const auto side = sideOf(normal);
    const auto random = sampler.nextIndependent();
    const Vec2 shift{.x = sampler.nextIndependent(), .y = sampler.nextIndependent()};
    const auto [level, fine, _] = levelAt(point, random);
    const auto read = [&](float size, bool isCoarse) -> Vec3 {
        const auto place = point + shiftIn(side.cell, size, shift);
        return find(hashOf(place, side.cell * size, level, side.index), isCoarse);
    };

    return read(fine, false) + read(std::ldexp(fine, coarseLevels), true);
}

auto LightGrid::inFog(
    const Vec3& point, Sampler& sampler
) const -> Vec3
{
    const auto [level, small, _] = levelAt(point, sampler.nextIndependent());
    const Vec3 random{
        sampler.nextIndependent(), sampler.nextIndependent(), sampler.nextIndependent()};
    const auto read = [&](float size, bool isCoarse) -> Vec3 {
        const auto place = point + ((random - Vec3{0.5F}) * size);
        return find(hashOf(place, Vec3{size}, level, fogSide), isCoarse);
    };

    return read(std::ldexp(small, fogLevels), false) +
           read(std::ldexp(small, fogLevels + coarseLevels), true);
}

} // namespace raytracer
