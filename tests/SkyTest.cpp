#include "raytracer/Scene/Sky.hpp"

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Environment.hpp"

#include <gtest/gtest.h>

namespace
{

using raytracer::Environment;
using raytracer::Sky;
using raytracer::Vec3;

auto colorAt(
    const Environment& environment, float height
) -> Vec3
{
    const auto image = environment.image.value_or(raytracer::Image<Vec3>{});
    const auto row = (90 - height) / 180 * static_cast<float>(image.size.height);
    return image[0, static_cast<int>(row)];
}

} // namespace

TEST(
    SkyTest, IsBlueAboveAndPalerAtTheHorizon
)
{
    const auto environment = Sky{}.paint(0);
    const auto above = colorAt(environment, 80);
    const auto horizon = colorAt(environment, 2);

    EXPECT_GT(above.z, above.x * 2);
    EXPECT_GT(horizon.x / horizon.z, above.x / above.z);
}

TEST(
    SkyTest, LowSunIsDimmerAndRedder
)
{
    const auto evening = Sky{.sunHeight = 3}.paint(0).sun.radiance;
    const auto noon = Sky{.sunHeight = 80}.paint(0).sun.radiance;

    EXPECT_LT(evening.x, noon.x);
    EXPECT_GT(evening.x / evening.z, noon.x / noon.z * 2);
}

TEST(
    SkyTest, SunKeepsItsLightWhenItGrows
)
{
    const auto small = Sky{.sunSize = 0.5F}.paint(0).sun;
    const auto large = Sky{.sunSize = 10}.paint(0).sun;

    EXPECT_NEAR(
        small.radiance.y * small.reach * small.reach,
        large.radiance.y * large.reach * large.reach,
        1e-4F
    );
}
