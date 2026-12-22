#include "raytracer/Render/Denoiser.hpp"

#include "Support.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Film.hpp"

#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>

using raytracer::Extent;
using raytracer::Film;
using raytracer::Vec3;
using raytracer::Vec4;

namespace
{

constexpr auto samples = 8;

auto noisyFilm(
    Extent size
) -> Film
{
    Random random;
    Film film(size);

    for (auto index = std::size_t{0}; index < size.area(); ++index)
    {
        const auto isLeft =
            index % static_cast<std::size_t>(size.width) < static_cast<std::size_t>(size.width) / 2;
        const auto albedo = isLeft ? 0.8F : 0.2F;
        film.albedo[index] = {
            .x = albedo * samples, .y = albedo * samples, .z = albedo * samples, .w = samples};
        film.normal[index] = {.x = 0, .y = 0, .z = samples, .w = samples};

        for (auto sample = 0; sample < samples; ++sample)
        {
            const auto value = albedo * random.number(0, 2);
            const auto add = [&](Vec4& total) -> void {
                total.x += value;
                total.y += value;
                total.z += value;
                total.w += 1;
            };
            add(film.color[index]);

            if (sample % 2 == 0)
            {
                add(film.evenColor[index]);
            }
        }
    }

    return film;
}

auto errorOf(
    const raytracer::Image<Vec3>& image
) -> float
{
    auto sum = 0.0F;

    for (auto y = 0; y < image.size.height; ++y)
    {
        for (auto x = 0; x < image.size.width; ++x)
        {
            const auto expected = x < image.size.width / 2 ? 0.8F : 0.2F;
            const auto gap = image[x, y].x - expected;
            sum += gap * gap;
        }
    }

    return std::sqrt(sum / static_cast<float>(image.pixels.size()));
}

} // namespace

TEST(
    DenoiserTest, RemovesNoiseAndKeepsEdges
)
{
    const auto film = noisyFilm({.width = 64, .height = 48});

    EXPECT_LT(errorOf(denoise(film)), errorOf(film.average()) / 5);
}

TEST(
    DenoiserTest, HandlesTinyAndEmptyFilms
)
{
    for (const auto size : {Extent{.width = 1, .height = 1}, Extent{.width = 3, .height = 50}})
    {
        const auto image = denoise(Film(size));
        EXPECT_EQ(image.size, size);
        expectNear(averageOf(image), {}, 0);
    }
}
