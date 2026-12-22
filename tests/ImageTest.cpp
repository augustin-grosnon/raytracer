#include "raytracer/Image/Image.hpp"

#include "Support.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <gtest/gtest.h>

using raytracer::Display;
using raytracer::Extent;
using raytracer::Image;
using raytracer::Rgba8;
using raytracer::Vec3;

namespace
{

auto gradient() -> Image<Vec3>
{
    Image<Vec3> image(Extent{.width = 16, .height = 8});

    for (auto y = 0; y < image.size.height; ++y)
    {
        for (auto x = 0; x < image.size.width; ++x)
        {
            image[x, y] = {static_cast<float>(x) / 15, static_cast<float>(y) / 7, 0.25F};
        }
    }

    return image;
}

} // namespace

TEST(
    DisplayTest, EncodesToSrgb
)
{
    Image<Vec3> image(Extent{.width = 1, .height = 1});
    image[0, 0] = {0.5F, 7, -1};

    EXPECT_EQ(toDisplay(image, {}).pixels.front(), (Rgba8{188, 255, 0, 255}));
    EXPECT_EQ(toDisplay(image, {.exposure = 1}).pixels.front(), (Rgba8{255, 255, 0, 255}));
}

TEST(
    DisplayTest, AcesKeepsDetailInBrightAreas
)
{
    Image<Vec3> image(Extent{.width = 2, .height = 1});
    image[0, 0] = Vec3{1.5F};
    image[1, 0] = Vec3{3};
    const auto shown = toDisplay(image, {.toneMapping = Display::ToneMapping::Aces});

    EXPECT_LT((shown[0, 0][0]), (shown[1, 0][0]));
}

TEST(
    ImageFileTest, PngRoundTripIsExact
)
{
    const auto path = writeFile("image.png", "");
    const auto image = gradient();
    ASSERT_TRUE(saveImage(image, {}, path));

    const auto loaded = raytracer::loadImage(path);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(loaded->size, image.size);
    EXPECT_EQ(loaded->pixels, toDisplay(image, {}).pixels);
}

TEST(
    ImageFileTest, HdrKeepsBrightValues
)
{
    const auto path = writeFile("image.hdr", "");
    auto image = gradient();
    image[3, 3] = {100, 50, 25};
    ASSERT_TRUE(saveImage(image, {}, path));

    const auto loaded = raytracer::loadHdrImage(path);
    ASSERT_TRUE(loaded);
    expectNear((*loaded)[3, 3], {100, 50, 25}, 1);
}

TEST(
    ImageFileTest, ReportsMissingFilesAndFolders
)
{
    EXPECT_FALSE(raytracer::loadImage("missing.png"));
    EXPECT_FALSE(saveImage(gradient(), {}, "/nowhere/image.png"));
    EXPECT_TRUE(raytracer::isSupportedOutput("a.JPG"));
    EXPECT_FALSE(raytracer::isSupportedOutput("a.bmp"));
}
