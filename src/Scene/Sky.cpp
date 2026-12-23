#include "raytracer/Scene/Sky.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Parallel.hpp"
#include "raytracer/Scene/Environment.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

// * lengths are in kilometers.
constexpr auto groundRadius = 6360.0F;
constexpr auto airRadius = 6460.0F;
constexpr auto viewer = Vec3{0, groundRadius + 0.2F, 0};

constexpr auto rayleigh = Vec3{5.802e-3F, 13.558e-3F, 33.1e-3F};
constexpr auto ozone = Vec3{0.650e-3F, 1.881e-3F, 0.085e-3F};
constexpr auto hazeDensity = 3.996e-3F;
constexpr auto hazeExtinction = 8.396e-3F;
constexpr auto hazeForward = 0.8F;

constexpr auto sunlight = 4.5F;
constexpr auto groundColor = 0.25F;
constexpr auto imageSize = Extent{.width = 1024, .height = 512};
constexpr auto viewSteps = 32;
constexpr auto sunSteps = 12;

struct Air
{
    float clean = 0;
    float haze = 0;
    float ozone = 0;

    [[nodiscard]] static auto at(
        const Vec3& point
    ) -> Air
    {
        const auto height = std::max(0.0F, length(point) - groundRadius);

        return {
            .clean = std::exp(-height / 8),
            .haze = std::exp(-height / 1.2F),
            .ozone = std::max(0.0F, 1 - (std::abs(height - 25) / 15)),
        };
    }
};

auto exponential(
    const Vec3& value
) -> Vec3
{
    return {std::exp(value.x), std::exp(value.y), std::exp(value.z)};
}

// * distance to a sphere around the center of the Earth, for a point inside or above it.
auto distanceTo(
    float radius, const Vec3& from, const Vec3& direction
) -> std::optional<float>
{
    const auto along = dot(from, direction);
    const auto closest = from - (direction * along);
    const auto inside = (radius * radius) - dot(closest, closest);

    if (inside < 0)
    {
        return std::nullopt;
    }

    const auto half = std::sqrt(inside);
    const auto isWithin = dot(from, from) < radius * radius;
    const auto distance = isWithin ? half - along : -half - along;
    return distance > 0 ? std::optional(distance) : std::nullopt;
}

struct Glow
{
    Vec3 clean;
    Vec3 haze;
    Vec3 again;

    [[nodiscard]] static auto mix(
        const Glow& a, const Glow& b, float share
    ) -> Glow
    {
        const auto between = [share](const Vec3& from, const Vec3& to) -> Vec3 {
            return (from * (1 - share)) + (to * share);
        };
        return {
            .clean = between(a.clean, b.clean),
            .haze = between(a.haze, b.haze),
            .again = between(a.again, b.again),
        };
    }
};

class Atmosphere
{
public:

    Atmosphere(
        const Vec3& toSun, float haze
    )
        : toSun_(toSun)
        , haze_(haze)
    {
        for (auto level = 0; level < levels; ++level)
        {
            echoes_[level] = echo(static_cast<float>(level) * levelHeight);
        }
    }

    // * share of the sunlight that reaches a point.
    [[nodiscard]] auto clearness(
        const Vec3& from
    ) const -> Vec3
    {
        if (distanceTo(groundRadius, from, toSun_))
        {
            return {};
        }

        const auto step = distanceTo(airRadius, from, toSun_).value_or(0) / sunSteps;
        Vec3 depth;

        for (auto index = 0; index < sunSteps; ++index)
        {
            const auto distance = (static_cast<float>(index) + 0.5F) * step;
            depth += extinction(Air::at(from + (toSun_ * distance))) * step;
        }

        return exponential(-depth);
    }

    // * the light of a direction, before the share that each scattering turns towards the viewer.
    [[nodiscard]] auto glow(
        const Vec3& direction
    ) const -> Glow
    {
        const auto reach = distanceTo(airRadius, viewer, direction).value_or(0);
        Glow result;

        static_cast<void>(march(
            viewer,
            direction,
            reach,
            [&](const Vec3& point, const Air& air, const Vec3& weight) -> void {
                const auto direct = weight * clearness(point);
                const auto clean = cleanScattering(air);
                const auto haze = hazeScattering(air);
                result.clean += direct * clean;
                result.haze += direct * haze;
                result.again += weight * (clean + haze) * echoAt(point);
            }
        ));

        return result;
    }

    [[nodiscard]] auto light(
        const Glow& glow, const Vec3& direction
    ) const -> Vec3
    {
        const auto cosine = dot(direction, toSun_);
        const auto cleanShare = 3 / (16 * pi) * (1 + (cosine * cosine));
        const auto spread = 1 + (hazeForward * hazeForward) - (2 * hazeForward * cosine);
        const auto hazeShare =
            (1 - (hazeForward * hazeForward)) / (4 * pi * spread * std::sqrt(spread));
        return ((glow.clean * cleanShare) + (glow.haze * hazeShare) + glow.again) * sunlight;
    }

private:

    static constexpr auto levels = 24;
    static constexpr auto levelHeight = 4.0F;

    // * light that already scattered at least once, around a point at some height. See Hillaire,
    // * A Scalable and Production Ready Sky and Atmosphere Rendering Technique, 2020.
    [[nodiscard]] auto echo(
        float height
    ) const -> Vec3
    {
        static constexpr auto rows = 8;
        static constexpr auto columns = 8;

        const Vec3 from{0, groundRadius + 0.01F + height, 0};
        Vec3 received;
        Vec3 kept;

        for (auto index = 0; index < rows * columns; ++index)
        {
            const auto row = index / columns;
            const auto cosine = 1 - (2 * (static_cast<float>(row) + 0.5F) / rows);
            const auto sine = std::sqrt(1 - (cosine * cosine));
            const auto turn = 2 * pi * (static_cast<float>(index % columns) + 0.5F) / columns;
            const Vec3 direction{sine * std::cos(turn), cosine, sine * std::sin(turn)};
            const auto toGround = distanceTo(groundRadius, from, direction);
            const auto reach =
                toGround ? *toGround : distanceTo(airRadius, from, direction).value_or(0);

            const auto left = march(
                from,
                direction,
                reach,
                [&](const Vec3& point, const Air& air, const Vec3& weight) -> void {
                    const auto scattered = weight * (cleanScattering(air) + hazeScattering(air));
                    received += scattered * clearness(point) / (4 * pi);
                    kept += scattered;
                }
            );

            if (toGround)
            {
                const auto up = normalize(from + (direction * *toGround));
                const auto lit = std::max(0.0F, dot(up, toSun_)) * groundColor / pi;
                received += left * clearness(up * (groundRadius + 0.01F)) * lit;
            }
        }

        const auto count = static_cast<float>(rows * columns);
        return received / count / (Vec3{1} - (kept / count));
    }

    [[nodiscard]] auto echoAt(
        const Vec3& point
    ) const -> Vec3
    {
        const auto level = std::clamp(
            (length(point) - groundRadius) / levelHeight, 0.0F, static_cast<float>(levels - 1)
        );
        const auto below = std::min(static_cast<std::size_t>(level), echoes_.size() - 2);
        const auto share = level - static_cast<float>(below);
        return (echoes_[below] * (1 - share)) + (echoes_[below + 1] * share);
    }

    // * visits a ray with the weight of each step, and returns the share of light left at the end.
    template <typename Visit>
    [[nodiscard]] auto march(
        const Vec3& from, const Vec3& direction, float reach, const Visit& visit
    ) const -> Vec3
    {
        Vec3 left{1};
        auto previous = 0.0F;

        for (auto index = 1; index <= viewSteps; ++index)
        {
            // * short steps near the start, where the air is often thick.
            const auto share = static_cast<float>(index) / viewSteps;
            const auto next = reach * share * share;
            const auto step = next - previous;
            const auto point = from + (direction * (previous + (step / 2)));
            const auto air = Air::at(point);
            const auto half = exponential(extinction(air) * (-step / 2));

            visit(point, air, left * half * step);
            left *= half * half;
            previous = next;
        }

        return left;
    }

    [[nodiscard]] static auto cleanScattering(
        const Air& air
    ) -> Vec3
    {
        return rayleigh * air.clean;
    }

    [[nodiscard]] auto hazeScattering(
        const Air& air
    ) const -> Vec3
    {
        return Vec3{hazeDensity * haze_ * air.haze};
    }

    [[nodiscard]] auto extinction(
        const Air& air
    ) const -> Vec3
    {
        return (rayleigh * air.clean) + Vec3{hazeExtinction * haze_ * air.haze} +
               (ozone * air.ozone);
    }

    Vec3 toSun_;
    float haze_;
    std::array<Vec3, levels> echoes_{};
};

auto directionAt(
    float column, float row
) -> Vec3
{
    const auto azimuth = (column - 0.5F) * 2 * pi;
    const auto sine = std::sin(row * pi);
    return {sine * std::cos(azimuth), std::cos(row * pi), -sine * std::sin(azimuth)};
}

// * half of the sky, the other half mirrors it. The glow changes slowly except near the horizon,
// * where the rows get closer.
class GlowMap
{
public:

    explicit GlowMap(
        const Atmosphere& atmosphere
    )
        : glows_(static_cast<std::size_t>((columns + 1) * (rows + 1)))
    {
        parallelFor(rows + 1, hardwareThreads(), [&](std::size_t line) -> void {
            const auto height = static_cast<float>(line) / rows;

            for (auto x = 0; x <= columns; ++x)
            {
                const auto column = static_cast<float>(x) / (2 * columns);
                glows_[(line * (columns + 1)) + static_cast<std::size_t>(x)] =
                    atmosphere.glow(directionAt(column, (1 - (height * height)) / 2));
            }
        });
    }

    [[nodiscard]] auto at(
        float column, float row
    ) const -> Glow
    {
        const auto x = column * 2 * columns;
        const auto y = std::sqrt(std::max(0.0F, 1 - (2 * row))) * rows;
        const auto left = std::min(static_cast<std::size_t>(x), std::size_t{columns - 1});
        const auto low = std::min(static_cast<std::size_t>(y), std::size_t{rows - 1});
        const auto line = [&](std::size_t index) -> Glow {
            const auto* const start = &glows_[(index * (columns + 1)) + left];
            return Glow::mix(start[0], start[1], x - static_cast<float>(left));
        };
        return Glow::mix(line(low), line(low + 1), y - static_cast<float>(low));
    }

private:

    static constexpr auto columns = 48;
    static constexpr auto rows = 80;

    std::vector<Glow> glows_;
};

} // namespace

auto Sky::paint(
    float rotation
) const -> Environment
{
    const auto toSun = directionAt(0.5F, (90 - sunHeight) / 180);
    const Atmosphere atmosphere(toSun, haze);
    const GlowMap glows(atmosphere);
    const auto horizon = imageSize.height / 2;

    Image<Vec3> image(imageSize);

    parallelFor(
        static_cast<std::size_t>(horizon), hardwareThreads(), [&](std::size_t line) -> void {
            const auto y = static_cast<int>(line);

            for (auto x = 0; x < imageSize.width / 2; ++x)
            {
                const auto column =
                    (static_cast<float>(x) + 0.5F) / static_cast<float>(imageSize.width);
                const auto row =
                    (static_cast<float>(y) + 0.5F) / static_cast<float>(imageSize.height);
                const auto color =
                    atmosphere.light(glows.at(column, row), directionAt(column, row));
                image[x, y] = color;
                image[imageSize.width - 1 - x, y] = color;
            }
        }
    );

    const auto sunColor = atmosphere.clearness(viewer) * sunlight;
    auto received = sunColor * std::max(0.0F, toSun.y);

    for (auto y = 0; y < horizon; ++y)
    {
        const auto angle =
            (static_cast<float>(y) + 0.5F) * pi / static_cast<float>(imageSize.height);
        const auto weight =
            std::sin(angle) * std::cos(angle) * 2 * pi * pi / static_cast<float>(imageSize.area());

        for (auto x = 0; x < imageSize.width; ++x)
        {
            received += image[x, y] * weight;
        }
    }

    std::ranges::fill(
        image.pixels | std::views::drop(imageSize.area() / 2), received * (groundColor / pi)
    );

    const auto reach = 2 * std::sin(sunSize * pi / 720);

    return {
        .color = Vec3{1},
        .image = std::move(image),
        .sun =
            Sun{
                .direction = directionAt(0.5F - (rotation / 360), (90 - sunHeight) / 180),
                .radiance = sunColor / (pi * reach * reach),
                .reach = reach,
            },
        .rotation = rotation,
    };
}

} // namespace raytracer
