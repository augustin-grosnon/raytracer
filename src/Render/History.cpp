#include "raytracer/Render/History.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/Parallel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace raytracer
{

namespace
{

constexpr auto mostSamples = 24.0F;
constexpr auto samplesAfterChange = 3.0F;
constexpr auto farAway = 1e6F;
constexpr auto distanceTolerance = 0.05F;
constexpr auto sameNormal = 0.8F;

auto sightOf(
    const Film& film, const CameraRays& camera, int x, int y
) -> History::Sight
{
    const auto index = film.indexOf(x, y);
    const auto count = film.color[index].w;
    const auto& normal = film.normal[index];

    if (!(count > 0))
    {
        return {};
    }

    const auto ray = camera.through(
        {.x = static_cast<float>(x) + 0.5F, .y = static_cast<float>(y) + 0.5F}, {.x = 0, .y = 0}
    );
    const auto isEnvironment = !(normal.w > 0);
    const auto point = ray.at(isEnvironment ? farAway : normal.w / count);

    return {
        .point = point,
        .distance = length(point - camera.origin),
        .normal = Vec3{normal.x, normal.y, normal.z} / count,
        .isEnvironment = isEnvironment,
        .isKnown = true,
    };
}

auto isSame(
    const History::Sight& a, const History::Sight& b, float distance
) -> bool
{
    if (a.isEnvironment || b.isEnvironment)
    {
        return a.isEnvironment == b.isEnvironment;
    }

    return std::abs(a.distance - distance) <= distance * distanceTolerance &&
           dot(a.normal, b.normal) >= sameNormal * length(a.normal) * length(b.normal);
}

auto addTo(
    Vec4& total, const Vec4& value, float weight
) -> void
{
    total.x += value.x * weight;
    total.y += value.y * weight;
    total.z += value.z * weight;
    total.w += value.w * weight;
}

} // namespace

auto History::blend(
    const Film& frame, const CameraRays& camera
) -> const Film&
{
    next_.size = frame.size;
    next_.color.resize(frame.size.area());
    next_.evenColor.resize(frame.size.area());
    next_.albedo.resize(frame.size.area());
    next_.normal.resize(frame.size.area());
    nextSights_.resize(frame.size.area());

    const auto eachRow = [&](const auto& work) -> void {
        parallelFor(
            static_cast<std::size_t>(frame.size.height),
            hardwareThreads(),
            [&](std::size_t row) -> void {
                for (auto x = 0; x < frame.size.width; ++x)
                {
                    work(x, static_cast<int>(row));
                }
            }
        );
    };

    eachRow([&](int x, int y) -> void {
        nextSights_[frame.indexOf(x, y)] = sightOf(frame, camera, x, y);
    });

    eachRow([&](int x, int y) -> void {
        const auto index = frame.indexOf(x, y);
        next_.color[index] = frame.color[index];
        next_.evenColor[index] = frame.evenColor[index];
        next_.albedo[index] = frame.albedo[index];
        next_.normal[index] = frame.normal[index];

        if (nextSights_[index].isKnown && !film_.color.empty())
        {
            reuse(x, y);
        }
    });

    return next_;
}

auto History::add(
    const Film& frame, const CameraRays& camera
) -> const Film&
{
    static_cast<void>(blend(frame, camera));
    std::swap(film_, next_);
    std::swap(sights_, nextSights_);
    camera_ = camera;
    return film_;
}

auto History::reuse(
    int x, int y
) -> void
{
    const auto target = next_.indexOf(x, y);
    auto& seen = nextSights_[target];
    std::array<const Sight*, 9> around{&seen};
    auto count = std::size_t{1};
    const auto* front = &seen;
    Vec2 toFront{.x = 0, .y = 0};

    for (auto row = std::max(0, y - 1); row <= std::min(next_.size.height - 1, y + 1); ++row)
    {
        for (auto column = std::max(0, x - 1); column <= std::min(next_.size.width - 1, x + 1);
             ++column)
        {
            const auto& other = nextSights_[next_.indexOf(column, row)];

            if (!other.isKnown || isSame(other, seen, seen.distance))
            {
                continue;
            }

            around[count++] = &other;
            seen.isMixed = true;

            if (!other.isEnvironment && (front->isEnvironment || other.distance < front->distance))
            {
                front = &other;
                toFront = {.x = static_cast<float>(column - x), .y = static_cast<float>(row - y)};
            }
        }
    }

    const auto [width, height] = film_.size;
    auto before = camera_.project(front->point);

    if (!before)
    {
        return;
    }

    before->x -= toFront.x * static_cast<float>(width) / static_cast<float>(next_.size.width);
    before->y -= toFront.y * static_cast<float>(height) / static_cast<float>(next_.size.height);

    const auto isInside = before->x > -1 && before->x < static_cast<float>(width + 1) &&
                          before->y > -1 && before->y < static_cast<float>(height + 1);

    if (!isInside)
    {
        return;
    }

    std::array<float, 9> distances{};

    for (auto index = std::size_t{0}; index < count; ++index)
    {
        distances[index] = length(around[index]->point - camera_.origin);
    }

    const auto left = std::floor(before->x - 0.5F);
    const auto top = std::floor(before->y - 0.5F);
    Vec4 color;
    Vec4 even;
    Vec4 albedo;
    Vec4 normal;
    auto total = 0.0F;

    for (auto corner = 0; corner < 4; ++corner)
    {
        const auto column = static_cast<int>(left) + (corner % 2);
        const auto line = static_cast<int>(top) + (corner / 2);

        if (column < 0 || line < 0 || column >= width || line >= height)
        {
            continue;
        }

        const auto index = film_.indexOf(column, line);
        const auto& known = sights_[index];

        auto isFamiliar = false;
        const auto isUsable = known.isKnown && (seen.isMixed || !known.isMixed);

        for (auto other = std::size_t{0}; other < count && isUsable && !isFamiliar; ++other)
        {
            isFamiliar = isSame(known, *around[other], distances[other]);
        }

        if (!isFamiliar)
        {
            continue;
        }

        const auto weight = (1 - std::abs(before->x - 0.5F - static_cast<float>(column))) *
                            (1 - std::abs(before->y - 0.5F - static_cast<float>(line)));
        addTo(color, film_.color[index], weight);
        addTo(even, film_.evenColor[index], weight);
        addTo(albedo, film_.albedo[index], weight);
        addTo(normal, film_.normal[index], weight);
        total += weight;
    }

    if (total < 0.01F)
    {
        return;
    }

    const auto share = std::min(1.0F, mostSamples * total / color.w) / total;
    addTo(next_.color[target], color, share);
    addTo(next_.evenColor[target], even, share);
    addTo(next_.albedo[target], albedo, share);
    addTo(next_.normal[target], normal, share);
}

auto History::fade() -> void
{
    for (auto index = std::size_t{0}; index < film_.color.size(); ++index)
    {
        const auto count = film_.color[index].w;

        if (count > samplesAfterChange)
        {
            const auto share = samplesAfterChange / count;

            for (auto* const layer : {&film_.color, &film_.evenColor, &film_.albedo, &film_.normal})
            {
                auto& value = (*layer)[index];
                value = {
                    .x = value.x * share,
                    .y = value.y * share,
                    .z = value.z * share,
                    .w = value.w * share,
                };
            }
        }
    }
}

auto History::forget() -> void
{
    film_ = {};
}

} // namespace raytracer
