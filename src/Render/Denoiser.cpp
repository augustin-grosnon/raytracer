#include "raytracer/Render/Denoiser.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/Parallel.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto passes = 5;
constexpr auto darkestAlbedo = 0.02F;

template <std::size_t Channels> class Planes
{
public:

    explicit Planes(
        Extent size
    )
        : width_(static_cast<std::size_t>(size.width))
        , area_(size.area())
        , values_(size.area() * Channels)
    {
    }

    [[nodiscard]] auto row(
        this auto& self, std::size_t channel, int y
    )
    {
        return std::span(self.values_)
            .subspan(
                (channel * self.area_) + (static_cast<std::size_t>(y) * self.width_), self.width_
            );
    }

private:

    std::size_t width_;
    std::size_t area_;
    std::vector<float> values_;
};

constexpr auto varianceChannel = std::size_t{3};

using Lighting = Planes<4>;
using Guides = Planes<6>;

auto averageOf(
    const Vec4& total, float count
) -> Vec3
{
    return count > 0 ? Vec3{total.x, total.y, total.z} / count : Vec3{};
}

auto averageOf(
    const Vec4& total
) -> Vec3
{
    return averageOf(total, total.w);
}

template <typename Task>
auto forEachRow(
    Extent size, const Task& task
) -> void
{
    parallelFor(
        static_cast<std::size_t>(size.height), hardwareThreads(), [&](std::size_t row) -> void {
            task(static_cast<int>(row));
        }
    );
}

// * within 5% of std::exp for negative values, and the compiler can vectorize it.
[[nodiscard]] auto fastExp(
    float value
) -> float
{
    return std::bit_cast<float>(
        static_cast<std::int32_t>((std::max(value, -80.0F) * 12102203.0F) + 1064866805.0F)
    );
}

auto split(
    const Film& film, Lighting& light, Guides& guides
) -> void
{
    forEachRow(film.size, [&](int y) -> void {
        for (auto x = std::size_t{0}; std::cmp_less(x, film.size.width); ++x)
        {
            const auto index = film.indexOf(static_cast<int>(x), y);
            const auto& all = film.color[index];
            const auto& even = film.evenColor[index];
            const Vec4 odd{
                .x = all.x - even.x,
                .y = all.y - even.y,
                .z = all.z - even.z,
                .w = all.w - even.w,
            };
            const auto albedo = maximum(averageOf(film.albedo[index]), Vec3{darkestAlbedo});
            const auto normal = averageOf(film.normal[index], all.w);
            const Vec3 scale{1 / albedo.x, 1 / albedo.y, 1 / albedo.z};
            const auto color = averageOf(all) * scale;
            const auto gap = odd.w > 0 ? luminance((averageOf(even) - averageOf(odd)) * scale) / 2
                                       : luminance(color);

            for (auto channel = std::size_t{0}; channel < 3; ++channel)
            {
                light.row(channel, y)[x] = color[channel];
                guides.row(channel, y)[x] = albedo[channel];
                guides.row(channel + 3, y)[x] = normal[channel];
            }

            light.row(varianceChannel, y)[x] = gap * gap;
        }
    });
}

// * a few samples say little about their own noise, so their neighbors tell it.
auto guessNoise(
    const Film& film, Lighting& light
) -> void
{
    static constexpr auto fewSamples = 4.0F;
    static constexpr auto radius = 2;
    const auto [width, height] = film.size;

    forEachRow(film.size, [&](int y) -> void {
        const auto variance = light.row(varianceChannel, y);

        for (auto x = 0; x < width; ++x)
        {
            const auto count = film.color[film.indexOf(x, y)].w;

            if (count >= fewSamples)
            {
                continue;
            }

            auto sum = 0.0F;
            auto total = 0.0F;

            for (auto row = std::max(y - radius, 0); row <= std::min(y + radius, height - 1); ++row)
            {
                for (auto column = std::max(x - radius, 0);
                     column <= std::min(x + radius, width - 1);
                     ++column)
                {
                    const auto index = static_cast<std::size_t>(column);
                    sum += luminance(
                        {light.row(0, row)[index],
                         light.row(1, row)[index],
                         light.row(2, row)[index]}
                    );
                    total += 1;
                }
            }

            const auto level = sum / total;
            auto& value = variance[static_cast<std::size_t>(x)];
            value = std::max(value, level * level / std::max(count, 1.0F));
        }
    });
}

// * removes isolated bright pixels, which the variance estimate cannot recognize.
auto withoutFireflies(
    const Lighting& source, Extent size
) -> Lighting
{
    auto result = source;

    forEachRow(size, [&](int y) -> void {
        const auto levelAt = [&](int column, int row) -> float {
            const auto x = static_cast<std::size_t>(column);
            return luminance({source.row(0, row)[x], source.row(1, row)[x], source.row(2, row)[x]});
        };

        for (auto x = 0; x < size.width; ++x)
        {
            auto brightest = 0.0F;

            for (auto row = std::max(y - 1, 0); row <= std::min(y + 1, size.height - 1); ++row)
            {
                for (auto column = std::max(x - 1, 0); column <= std::min(x + 1, size.width - 1);
                     ++column)
                {
                    if (column != x || row != y)
                    {
                        brightest = std::max(brightest, levelAt(column, row));
                    }
                }
            }

            if (const auto level = levelAt(x, y); level > brightest)
            {
                const auto index = static_cast<std::size_t>(x);

                for (auto channel = std::size_t{0}; channel < varianceChannel; ++channel)
                {
                    result.row(channel, y)[index] *= brightest / level;
                }

                auto& variance = result.row(varianceChannel, y)[index];
                variance = std::min(variance, brightest * brightest);
            }
        }
    });

    return result;
}

struct Tap
{
    int row = 0;
    std::ptrdiff_t shift = 0;
    std::size_t first = 0;
    std::size_t last = 0;
    float weight = 0;
};

template <std::size_t Size, typename Visit>
auto forEachTap(
    Extent size, int y, int step, const std::array<float, Size>& kernel, const Visit& visit
) -> void
{
    constexpr auto radius = static_cast<int>(Size) - 1;

    for (auto offsetY = -radius; offsetY <= radius; ++offsetY)
    {
        const auto row = y + (offsetY * step);

        if (row < 0 || row >= size.height)
        {
            continue;
        }

        for (auto offsetX = -radius; offsetX <= radius; ++offsetX)
        {
            const auto shift = offsetX * step;
            const auto first = std::max(0, -shift);

            visit(
                Tap{
                    .row = row,
                    .shift = shift,
                    .first = static_cast<std::size_t>(first),
                    .last = static_cast<std::size_t>(
                        std::max(first, std::min(size.width, size.width - shift))
                    ),
                    .weight = kernel[static_cast<std::size_t>(std::abs(offsetX))] *
                              kernel[static_cast<std::size_t>(std::abs(offsetY))],
                }
            );
        }
    }
}

auto sharpnessOf(
    const Lighting& source, Extent size, int y
) -> std::vector<float>
{
    static constexpr std::array kernel{2.0F, 1.0F};
    static constexpr auto tolerance = 3.0F;

    std::vector<float> sharpness(static_cast<std::size_t>(size.width));
    std::vector<float> totals(sharpness.size());

    forEachTap(size, y, 1, kernel, [&](const Tap& tap) -> void {
        const auto* const variance = source.row(varianceChannel, tap.row).data() + tap.shift;

        for (auto x = tap.first; x < tap.last; ++x)
        {
            sharpness[x] += variance[x] * tap.weight;
            totals[x] += tap.weight;
        }
    });

    for (auto x = std::size_t{0}; x < sharpness.size(); ++x)
    {
        sharpness[x] = 1 / ((tolerance * std::sqrt(sharpness[x] / totals[x])) + 1e-5F);
    }

    return sharpness;
}

// * edge-avoiding wavelets guided by variance, from Schied et al. 2017.
auto filter(
    const Lighting& source, const Guides& guides, Extent size, int step
) -> Lighting
{
    static constexpr std::array kernel{3.0F / 8, 1.0F / 4, 1.0F / 16};
    static constexpr auto albedoSharpness = 50.0F;
    static constexpr auto normalSharpness = 32.0F;

    Lighting result(size);

    forEachRow(size, [&](int y) -> void {
        const auto rowsOf = [](auto& planes, int row, std::ptrdiff_t shift) -> auto {
            return [&planes, row, shift](std::size_t channel) -> auto* {
                return planes.row(channel, row).data() + shift;
            };
        };

        const auto width = static_cast<std::size_t>(size.width);
        const auto sharpness = sharpnessOf(source, size, y);
        const auto center = rowsOf(source, y, 0);
        const auto guide = rowsOf(guides, y, 0);
        const auto output = rowsOf(result, y, 0);
        std::vector<float> weights(width);
        std::vector<float> totals(width);

        forEachTap(size, y, step, kernel, [&](const Tap& tap) -> void {
            const auto other = rowsOf(source, tap.row, tap.shift);
            const auto otherGuide = rowsOf(guides, tap.row, tap.shift);

            const auto addGap = [&](std::size_t firstChannel, float scale) -> void {
                const auto* const a0 = guide(firstChannel);
                const auto* const a1 = guide(firstChannel + 1);
                const auto* const a2 = guide(firstChannel + 2);
                const auto* const b0 = otherGuide(firstChannel);
                const auto* const b1 = otherGuide(firstChannel + 1);
                const auto* const b2 = otherGuide(firstChannel + 2);
                auto* const sum = weights.data();

                for (auto x = tap.first; x < tap.last; ++x)
                {
                    const Vec3 gap{a0[x] - b0[x], a1[x] - b1[x], a2[x] - b2[x]};
                    sum[x] -= dot(gap, gap) * scale;
                }
            };

            std::ranges::fill(weights, 0.0F);
            addGap(0, albedoSharpness);
            addGap(3, normalSharpness);

            const auto* const red = center(0);
            const auto* const green = center(1);
            const auto* const blue = center(2);
            const auto* const otherRed = other(0);
            const auto* const otherGreen = other(1);
            const auto* const otherBlue = other(2);
            auto* const weight = weights.data();
            auto* const total = totals.data();

            for (auto x = tap.first; x < tap.last; ++x)
            {
                const auto gap = luminance(
                    {red[x] - otherRed[x], green[x] - otherGreen[x], blue[x] - otherBlue[x]}
                );
                weight[x] = tap.weight * fastExp(weight[x] - (std::abs(gap) * sharpness[x]));
                total[x] += weight[x];
            }

            for (auto channel = std::size_t{0}; channel < varianceChannel; ++channel)
            {
                const auto* const from = other(channel);
                auto* const to = output(channel);

                for (auto x = tap.first; x < tap.last; ++x)
                {
                    to[x] += from[x] * weight[x];
                }
            }

            const auto* const from = other(varianceChannel);
            auto* const to = output(varianceChannel);

            for (auto x = tap.first; x < tap.last; ++x)
            {
                to[x] += from[x] * weight[x] * weight[x];
            }
        });

        for (auto channel = std::size_t{0}; channel <= varianceChannel; ++channel)
        {
            auto* const values = output(channel);

            for (auto x = std::size_t{0}; x < width; ++x)
            {
                values[x] /= channel == varianceChannel ? totals[x] * totals[x] : totals[x];
            }
        }
    });

    return result;
}

} // namespace

auto denoise(
    const Film& film
) -> Image<Vec3>
{
    Lighting light(film.size);
    Guides guides(film.size);
    split(film, light, guides);
    guessNoise(film, light);
    light = withoutFireflies(light, film.size);

    for (auto pass = 0; pass < passes; ++pass)
    {
        light = filter(light, guides, film.size, 1 << pass);
    }

    Image<Vec3> result(film.size);

    forEachRow(film.size, [&](int y) -> void {
        for (auto x = 0; x < film.size.width; ++x)
        {
            const auto index = static_cast<std::size_t>(x);
            result[x, y] = {
                light.row(0, y)[index] * guides.row(0, y)[index],
                light.row(1, y)[index] * guides.row(1, y)[index],
                light.row(2, y)[index] * guides.row(2, y)[index],
            };
        }
    });

    return result;
}

} // namespace raytracer
