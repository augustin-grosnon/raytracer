#include "Support.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <gtest/gtest.h>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

using raytracer::DeviceKind;
using raytracer::Vec3;

namespace
{

constexpr std::string_view smallImage =
    "image = { width = 16; height = 16; samples = 64; depth = 12; };";

constexpr std::string_view mixedScene = R"(
    image = { width = 48; height = 40; samples = 128; depth = 8; };
    camera = { position = [0.0, 2.0, 9.0]; target = [0.0, 1.0, 0.0]; fieldOfView = 45.0;
               aperture = 0.1; };
    environment = { color = [0.2, 0.25, 0.3]; };
    materials = {
        floor = { type = "diffuse"; texture = { type = "checker"; size = 0.7;
                  even = [0.9, 0.9, 0.9]; odd = { type = "marble"; frequency = 4.0; }; }; };
        glass = { type = "glass"; };
        steel = { type = "metal"; color = [0.8, 0.8, 0.9]; roughness = 0.3; };
        shiny = { type = "plastic"; color = [0.8, 0.2, 0.1]; roughness = 0.2; };
        frosted = { type = "glass"; roughness = 0.4; };
        gem = { type = "glass"; refractiveIndex = 2.0; dispersion = 0.1; };
        bubble = { type = "glass"; thin = true; refractiveIndex = 1.0; film = { thickness = 400.0; }; };
        chalk = { type = "diffuse"; roughness = 0.8; };
        lamp = { type = "light"; color = [1.0, 0.9, 0.7]; intensity = 12.0; };
        cloud = { type = "diffuse"; texture = { type = "turbulence"; frequency = 3.0; }; };
        pan = { type = "copper"; roughness = 0.5; brushed = 0.9; };
        cloth = { type = "velvet"; color = [0.5, 0.05, 0.1]; };
        leaf = { type = "paper"; color = [0.4, 0.7, 0.2]; };
        milk = { type = "liquid"; color = [0.9, 0.8, 0.6]; cloudiness = 3.0; };
    };
    objects = (
        { type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0]; v = [0.0, 0.0, -18.0];
          material = "floor"; },
        { type = "sphere"; center = [-2.5, 1.0, 0.0]; radius = 1.0; material = "glass"; },
        { type = "torus"; center = [0.0, 1.0, 0.0]; radius = 0.8; tubeRadius = 0.25;
          material = "steel"; },
        { type = "cone"; center = [2.4, 0.0, 0.0]; radius = 0.9; height = 2.0;
          material = "shiny"; },
        { type = "cylinder"; center = [0.0, 0.0, -3.0]; radius = 1.0; height = 1.5;
          material = "cloud"; transforms = ( { rotate = 20.0; axis = "z"; } ); },
        { type = "box"; from = [-4.0, 0.0, -3.0]; to = [-3.0, 2.0, -2.0]; material = "steel"; },
        { type = "sphere"; center = [1.2, 0.6, 2.0]; radius = 0.6; medium = { density = 1.5;
          color = [0.5, 0.8, 0.9]; }; },
        { type = "sphere"; center = [1.6, 0.8, 2.2]; radius = 0.6; medium = { density = 0.8; }; },
        { type = "sphere"; center = [-1.0, 0.5, 2.5]; radius = 0.5; material = "frosted"; },
        { type = "box"; from = [-3.0, 0.0, 1.5]; to = [-2.2, 0.8, 2.3]; material = "gem";
          medium = { absorption = [0.2, 0.8, 1.5]; }; },
        { type = "sphere"; center = [0.4, 2.6, 1.0]; radius = 0.5; material = "bubble"; },
        { type = "sphere"; center = [3.2, 0.4, 2.0]; radius = 0.4; material = "chalk"; },
        { type = "sphere"; center = [-1.5, 2.8, 0.0]; radius = 0.6; medium = { density = 1.2;
          forward = 0.6; }; },
        { type = "menger"; center = [-5.2, 0.8, 1.0]; size = 1.6; levels = 3; material = "chalk";
          transforms = ( { rotate = 30.0; axis = "y"; } ); },
        { type = "sierpinski"; center = [4.6, 0.0, 0.5]; size = 1.8; levels = 4;
          material = "shiny"; },
        { type = "tanglecube"; center = [-4.8, 3.0, -1.0]; size = 1.6; material = "gem"; },
        { type = "moebius"; center = [1.0, 3.8, -1.0]; radius = 0.8; width = 0.5;
          material = "chalk"; transforms = ( { rotate = 50.0; axis = "x"; } ); },
        { type = "infiniteCylinder"; center = [6.0, 0.0, -6.0]; radius = 0.5;
          material = "shiny"; },
        { type = "sphere"; center = [-0.4, 3.9, 0.4]; radius = 0.5; material = "pan"; },
        { type = "sphere"; center = [2.6, 2.7, 0.0]; radius = 0.5; material = "cloth"; },
        { type = "quad"; corner = [-2.6, 4.2, 0.0]; u = [1.0, 0.0, 0.3]; v = [0.0, 1.0, 0.2];
          material = "leaf"; },
        { type = "waves"; from = [0.6, 0.02, 3.0]; to = [2.6, 0.5, 4.0]; material = "milk"; },
        { type = "sphere"; center = [3.0, 4.0, 2.0]; radius = 0.4; material = "lamp"; },
        { type = "triangle"; a = [-3.0, 4.0, 0.0]; b = [-3.0, 4.0, 1.0]; c = [-2.0, 4.0, 0.0];
          material = "lamp"; }
    );
)";

auto hasGpu() -> bool
{
    return raytracer::deviceNames().size() > 1;
}

class MaterialTest
    : public testing::TestWithParam<std::tuple<DeviceKind, std::pair<const char*, const char*>>>
{
};

class DeviceTest : public testing::TestWithParam<DeviceKind>
{
protected:

    auto SetUp() -> void override
    {
        if (GetParam() == DeviceKind::Gpu && !hasGpu())
        {
            GTEST_SKIP() << "no GPU";
        }
    }

    [[nodiscard]] static auto renderScene(
        const std::string& text
    ) -> raytracer::Image<Vec3>
    {
        return render(sceneFrom(text), GetParam());
    }
};

} // namespace

TEST_P(
    MaterialTest, WhiteObjectsVanishInWhiteLight
)
{
    const auto& [device, material] = GetParam();

    if (device == DeviceKind::Gpu && !hasGpu())
    {
        GTEST_SKIP() << "no GPU";
    }

    const auto text = std::format(
        R"(image = {{ width = 16; height = 16; samples = 64; depth = 200; }};
           camera = {{ position = [0.0, 0.0, 3.0]; }}; environment = {{ color = [1.0, 1.0, 1.0]; }};
           objects = ( {{ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                          material = {{ {} }}; }} );)",
        material.second
    );

    expectNear(averageOf(render(sceneFrom(text), device)), Vec3{1}, 0.01F);
}

INSTANTIATE_TEST_SUITE_P(
    Materials,
    MaterialTest,
    testing::Combine(
        testing::Values(DeviceKind::Cpu, DeviceKind::Gpu),
        testing::Values(
            std::pair{"Diffuse", R"(type = "diffuse";)"},
            std::pair{"Chalk", R"(type = "diffuse"; roughness = 1.0;)"},
            std::pair{"Mirror", R"(type = "metal";)"},
            std::pair{"SatinMetal", R"(type = "metal"; roughness = 0.3;)"},
            std::pair{"RoughMetal", R"(type = "metal"; roughness = 0.9;)"},
            std::pair{"ColoredMetal", R"(type = "metal"; film = { thickness = 300.0; };)"},
            std::pair{"Glass", R"(type = "glass";)"},
            std::pair{"SatinGlass", R"(type = "glass"; roughness = 0.4;)"},
            std::pair{"FrostedGlass", R"(type = "glass"; roughness = 0.9;)"},
            std::pair{"Gem", R"(type = "glass"; dispersion = 0.1;)"},
            std::pair{"ColoredGlass", R"(type = "glass"; film = { thickness = 300.0; };)"},
            std::pair{"Pane", R"(type = "glass"; thin = true;)"},
            std::pair{"BrushedMetal", R"(type = "metal"; roughness = 0.5; brushed = 0.8;)"},
            std::pair{"Velvet", R"(type = "velvet";)"},
            std::pair{"Paper", R"(type = "paper"; through = 0.3;)"},
            std::pair{"Water", R"(type = "liquid"; color = [1.0, 1.0, 1.0];)"},
            std::pair{"Wax", R"(type = "wax"; color = [1.0, 1.0, 1.0]; cloudiness = 2.0;)"}
        )
    ),
    [](const auto& test) -> std::string {
        return std::string(std::get<1>(test.param).first) +
               (std::get<0>(test.param) == DeviceKind::Cpu ? "Cpu" : "Gpu");
    }
);

TEST_P(
    DeviceTest, SphereLightMatchesTheAnalyticIrradiance
)
{
    const auto image = renderScene(
        std::format(
            R"({} camera = {{ position = [3.0, 1.0, 0.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 0.5; }};
           objects = ( {{ type = "sphere"; center = [0.0, 4.0, 0.0]; radius = 1.0;
                          material = {{ type = "light"; intensity = 8.0; }}; }},
                       {{ type = "quad"; corner = [-5.0, 0.0, 5.0]; u = [10.0, 0.0, 0.0];
                          v = [0.0, 0.0, -10.0];
                          material = {{ type = "diffuse"; color = [1.0, 0.5, 0.0]; }}; }} );)",
            smallImage
        )
    );

    expectNear(averageOf(image), {0.5F, 0.25F, 0}, 0.005F);
}

TEST_P(
    DeviceTest, MirrorLightsLikeASecondLamp
)
{
    const auto scene = [](std::string_view object) -> std::string {
        return std::format(
            R"(image = {{ width = 16; height = 16; samples = 4096; depth = 4; }};
               camera = {{ position = [3.0, 3.0, 0.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 30.0; }};
               objects = ( {{ type = "sphere"; center = [0.0, 4.0, 0.0]; radius = 1.0;
                              material = {{ type = "light"; intensity = 8.0; }}; }},
                           {{ type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0];
                              v = [0.0, 0.0, -18.0]; material = {{ type = "diffuse"; }}; }},
                           {{ {} }} );)",
            object
        );
    };
    const auto mirror = renderScene(scene(
        R"(type = "quad"; corner = [-2.0, 0.0, 2.5]; u = [0.0, 0.0, -5.0]; v = [0.0, 4.5, 0.0];
           material = { type = "metal"; };)"
    ));
    const auto lamp = renderScene(scene(
        R"(type = "sphere"; center = [-4.0, 4.0, 0.0]; radius = 1.0;
           material = { type = "light"; intensity = 8.0; };)"
    ));

    expectNear(averageOf(mirror), averageOf(lamp), 0.01F);
}

TEST_P(
    DeviceTest, GlassAroundALampMagnifiesIt
)
{
    const auto scene = [](std::string_view lamp) -> std::string {
        return std::format(
            R"(image = {{ width = 16; height = 16; samples = 4096; depth = 16; }};
               camera = {{ position = [3.0, 3.0, 0.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 30.0; }};
               objects = ( {{ type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0];
                              v = [0.0, 0.0, -18.0]; material = {{ type = "diffuse"; }}; }},
                           {} );)",
            lamp
        );
    };
    const auto bulb = renderScene(scene(
        R"({ type = "sphere"; center = [0.0, 2.0, 0.0]; radius = 0.2;
             material = { type = "light"; intensity = 30.0; }; },
           { type = "sphere"; center = [0.0, 2.0, 0.0]; radius = 0.5;
             material = { type = "glass"; }; })"
    ));
    const auto lamp = renderScene(scene(
        R"({ type = "sphere"; center = [0.0, 2.0, 0.0]; radius = 0.3;
             material = { type = "light"; intensity = 30.0; }; })"
    ));

    expectNear(averageOf(bulb) / averageOf(lamp).x, Vec3{0.96F}, 0.03F);
}

TEST_P(
    DeviceTest, SphereLightKeepsItsLightUpClose
)
{
    constexpr auto distance = 1.002F;
    const auto image = renderScene(
        std::format(
            R"({} camera = {{ position = [0.02, 0.001, 0.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 0.5; }};
           objects = ( {{ type = "sphere"; center = [0.0, {}, 0.0]; radius = 1.0;
                          material = {{ type = "light"; }}; }},
                       {{ type = "quad"; corner = [-5.0, 0.0, 5.0]; u = [10.0, 0.0, 0.0];
                          v = [0.0, 0.0, -10.0];
                          material = {{ type = "diffuse"; color = [0.5, 0.5, 0.5]; }}; }} );)",
            smallImage,
            distance
        )
    );

    EXPECT_NEAR(averageOf(image).x, 0.5F / (distance * distance), 0.01F);
}

TEST_P(
    DeviceTest, FlatLampLightsTheSameFarFromTheOrigin
)
{
    const auto lightAt = [](float x) -> float {
        return averageOf(
                   renderScene(
                       std::format(
                           R"({} camera = {{ position = [{:f}, 3.0, 3.0]; target = [{:f}, 0.0, 0.0];
                                              fieldOfView = 1.0; }};
               objects = ( {{ type = "quad"; corner = [-90.0, 0.0, 90.0]; u = [180.0, 0.0, 0.0];
                              v = [0.0, 0.0, -180.0]; material = {{ type = "diffuse"; }}; }},
                           {{ type = "quad"; corner = [{:f}, 0.7, -0.125]; u = [0.25, 0.0, 0.0];
                              v = [0.0, 0.0, 0.25];
                              material = {{ type = "light"; intensity = 14.0; }}; }} );)",
                           smallImage,
                           x,
                           x,
                           x - 0.125F
                       )
                   )
        )
            .x;
    };

    EXPECT_NEAR(lightAt(50), lightAt(0), 0.01F);
}

TEST_P(
    DeviceTest, FogFollowsBeerLambert
)
{
    const auto image = renderScene(
        std::format(
            R"({} camera = {{ position = [0.0, 0.0, 5.0]; fieldOfView = 0.5; }};
           environment = {{ color = [2.0, 2.0, 2.0]; }};
           objects = ( {{ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                          medium = {{ density = 0.7; color = [0.0, 0.0, 0.0]; }}; }} );)",
            smallImage
        )
    );

    EXPECT_NEAR(averageOf(image).x, 2 * std::exp(-1.4F), 0.02F);
}

TEST_P(
    DeviceTest, AbsorptionFollowsBeerLambert
)
{
    const auto image = renderScene(
        std::format(
            R"({} camera = {{ position = [0.0, 0.0, 5.0]; fieldOfView = 0.5; }};
           environment = {{ color = [2.0, 2.0, 2.0]; }};
           objects = ( {{ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                          medium = {{ absorption = [0.0, 0.5, 2.0]; }}; }} );)",
            smallImage
        )
    );

    expectNear(averageOf(image), {2, 2 * std::exp(-1.0F), 2 * std::exp(-4.0F)}, 0.01F);
}

TEST_P(
    DeviceTest, FogKeepsAllTheLightItScatters
)
{
    for (const std::string_view forward : {"-0.8", "0.0", "0.9"})
    {
        const auto image = renderScene(
            std::format(
                R"(image = {{ width = 16; height = 16; samples = 64; depth = 200; }};
               camera = {{ position = [0.0, 0.0, 3.0]; }};
               environment = {{ color = [1.0, 1.0, 1.0]; }};
               objects = ( {{ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                              medium = {{ density = 2.0; forward = {}; }}; }} );)",
                forward
            )
        );

        SCOPED_TRACE(forward);
        expectNear(averageOf(image), Vec3{1}, 0.01F);
    }
}

TEST_P(
    DeviceTest, EnvironmentImageLightsLikeItsAverage
)
{
    raytracer::Image<Vec3> sky({.width = 32, .height = 16});

    for (auto y = 0; y < sky.size.height; ++y)
    {
        for (auto x = 0; x < sky.size.width; ++x)
        {
            sky[x, y] = Vec3{y < sky.size.height / 2 ? 2.0F : 0.0F};
        }
    }

    sky[5, 2] = Vec3{40};
    ASSERT_TRUE(saveImage(sky, {}, writeFile("sky.hdr", "")));

    const auto scene = [](std::string_view samples) -> std::string {
        return std::format(
            R"(image = {{ width = 8; height = 8; samples = {}; depth = 3; }};
               camera = {{ position = [0.0, 1.0, 3.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 0.5; }};
               environment = {{ image = "sky.hdr"; rotation = 30.0; }};
               objects = ( {{ type = "quad"; corner = [-5.0, 0.0, 5.0]; u = [10.0, 0.0, 0.0];
                              v = [0.0, 0.0, -10.0]; material = {{ type = "diffuse"; }}; }} );)",
            samples
        );
    };

    auto expected = 0.0F;
    constexpr auto pi = std::numbers::pi_v<float>;

    for (auto y = 0; y < sky.size.height / 2; ++y)
    {
        const auto top = static_cast<float>(y) * pi / static_cast<float>(sky.size.height);
        const auto bottom = static_cast<float>(y + 1) * pi / static_cast<float>(sky.size.height);
        const auto share = (std::pow(std::sin(bottom), 2.0F) - std::pow(std::sin(top), 2.0F)) /
                           static_cast<float>(sky.size.width);

        for (auto x = 0; x < sky.size.width; ++x)
        {
            expected += sky[x, y].x * share;
        }
    }

    EXPECT_NEAR(averageOf(renderScene(scene("256"))).x, expected, expected * 0.01F);
}

TEST_P(
    DeviceTest, SkyAndSunLightTheGround
)
{
    constexpr auto pi = std::numbers::pi_v<float>;
    const auto scene = sceneFrom(
        R"(image = { width = 8; height = 8; samples = 1024; depth = 3; };
           camera = { position = [0.0, 1.0, 3.0]; target = [0.0, 0.0, 0.0]; fieldOfView = 0.5; };
           environment = { sky = { sunHeight = 40.0; sunSize = 3.0; }; rotation = 30.0; };
           objects = ( { type = "quad"; corner = [-5.0, 0.0, 5.0]; u = [10.0, 0.0, 0.0];
                         v = [0.0, 0.0, -10.0]; material = { type = "diffuse"; }; } );)"
    );
    const auto& sun = scene.environment.sun;
    const auto image = scene.environment.image.value_or(raytracer::Image<Vec3>{});
    auto expected = sun.radiance * sun.reach * sun.reach * std::sin(40 * pi / 180);

    for (auto y = 0; y < image.size.height / 2; ++y)
    {
        const auto angle =
            (static_cast<float>(y) + 0.5F) * pi / static_cast<float>(image.size.height);
        const auto weight = pi * std::sin(2 * angle) / static_cast<float>(image.size.area());

        for (auto x = 0; x < image.size.width; ++x)
        {
            expected += image[x, y] * weight;
        }
    }

    expectNear(averageOf(render(scene, GetParam())), expected, 0.01F * expected.x);
}

TEST_P(
    DeviceTest, EmissionIsOneSided
)
{
    const auto scene = [](std::string_view position) -> std::string {
        return std::format(
            R"({} camera = {{ position = {}; fieldOfView = 5.0; }};
               objects = ( {{ type = "quad"; corner = [-1.0, -1.0, 0.0]; u = [2.0, 0.0, 0.0];
                              v = [0.0, 2.0, 0.0]; material = {{ type = "light"; }}; }} );)",
            smallImage,
            position
        );
    };

    expectNear(averageOf(renderScene(scene("[0.0, 0.0, 5.0]"))), Vec3{1}, 1e-4F);
    expectNear(averageOf(renderScene(scene("[0.0, 0.0, -5.0]"))), Vec3{0}, 1e-4F);
}

TEST_P(
    DeviceTest, CutHidesWhatIsClose
)
{
    const auto scene = [](float cut) -> std::string {
        return std::format(
            R"({} camera = {{ position = [0.0, 0.0, 9.0]; fieldOfView = 5.0; cut = {:.1f}; }};
               objects = ( {{ type = "sphere"; center = [0.0, 0.0, 5.0]; radius = 1.0;
                              material = {{ type = "diffuse"; color = [0.0, 0.0, 0.0]; }}; }},
                           {{ type = "quad"; corner = [-1.0, -1.0, 0.0]; u = [2.0, 0.0, 0.0];
                              v = [0.0, 2.0, 0.0]; material = {{ type = "light"; }}; }} );)",
            smallImage,
            cut
        );
    };

    expectNear(averageOf(renderScene(scene(0))), Vec3{0}, 1e-4F);
    expectNear(averageOf(renderScene(scene(6))), Vec3{1}, 1e-4F);
}

TEST_P(
    DeviceTest, FilmKeepsTheDistanceToWhatIsSeen
)
{
    const auto distances = [](std::string_view fog) -> std::pair<float, float> {
        const auto scene = std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(sceneFrom(
                std::format(
                    R"({} camera = {{ position = [0.0, 0.0, 9.0]; fieldOfView = 5.0; }};
                   objects = ( {{ type = "quad"; corner = [-1.0, -1.0, 0.0]; u = [2.0, 0.0, 0.0];
                                  v = [0.0, 1.0, 0.0]; material = {{ type = "diffuse"; }}; }}
                               {} );)",
                    smallImage,
                    fog
                )
            ))
        );
        const auto device = raytracer::createDevice(scene, {.kind = GetParam()});

        if (!device)
        {
            throw std::runtime_error(device.error().message);
        }

        (*device)->start(scene->scene.camera, {.width = 16, .height = 16});
        (*device)->render(std::array{0U}, {.first = 0, .count = 4});
        const auto& film = (*device)->film();
        return {film.normal[film.indexOf(8, 1)].w / 4, film.normal[film.indexOf(8, 14)].w / 4};
    };

    const auto [above, wall] = distances("");
    EXPECT_FLOAT_EQ(above, 0);
    EXPECT_NEAR(wall, 9, 0.02F);

    const auto inFog = distances(
        R"(, { type = "sphere"; center = [0.0, 0.0, 9.0]; radius = 20.0;
               medium = { density = 0.2; }; })"
    );
    EXPECT_NEAR(inFog.second, 9, 0.02F);
}

TEST_P(
    DeviceTest, LampsLightWhatGlassCovers
)
{
    const auto scene = [](std::string_view floor, std::string_view cover) -> std::string {
        return std::format(
            R"(image = {{ width = 64; height = 64; samples = 256; depth = 40; }};
               camera = {{ position = [0.0, 4.0, 3.0]; target = [0.0, 0.0, 0.0];
                           fieldOfView = 14.0; }};
               objects = ( {{ type = "sphere"; center = [1.5, 5.0, -1.0]; radius = 0.4;
                              material = {{ type = "light"; intensity = 30.0; }}; }},
                           {{ type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0];
                              v = [0.0, 0.0, -18.0]; material = {{ {} }}; }},
                           {{ type = "box"; from = [-1.0, 0.2, -1.0]; to = [1.0, 0.7, 1.0];
                              {} }} );)",
            floor,
            cover
        );
    };
    constexpr std::string_view clear = R"(material = { type = "glass"; refractiveIndex = 1.0; };)";
    constexpr std::string_view air = R"(medium = { density = 0.00001; };)";
    constexpr std::string_view fog = R"(medium = { density = 1.5; color = [0.9, 0.6, 0.3]; };)";

    for (const auto* const floor :
         {R"(type = "diffuse"; color = [0.8, 0.5, 0.2];)",
          R"(type = "plastic"; roughness = 0.4; color = [0.8, 0.5, 0.2];)"})
    {
        const auto open = averageOf(renderScene(scene(floor, air)));
        const auto covered = averageOf(renderScene(scene(floor, clear)));
        expectNear(covered, open, 0.02F * luminance(open));
    }

    constexpr std::string_view black = R"(type = "diffuse"; color = [0.0, 0.0, 0.0];)";
    const auto open = averageOf(renderScene(scene(black, fog)));
    const auto covered = averageOf(renderScene(scene(black, std::format("{} {}", clear, fog))));
    expectNear(covered, open, 0.06F * luminance(open));
}

TEST_P(
    DeviceTest, GlossyFloorReflectsTheSkyThroughGlass
)
{
    const auto scene = [](std::string_view bubble) -> std::string {
        return std::format(
            R"(image = {{ width = 32; height = 16; samples = 256; depth = 6; }};
               camera = {{ position = [0.0, 1.0, 6.0]; target = [0.0, -0.4, 0.0];
                           fieldOfView = 10.0; }};
               environment = {{ sky = {{ sunHeight = 60.0; }}; }};
               objects = ( {{ type = "quad"; corner = [-9.0, 0.0, 9.0]; u = [18.0, 0.0, 0.0];
                              v = [0.0, 0.0, -18.0];
                              material = {{ type = "plastic"; roughness = 0.1;
                                            color = [0.02, 0.02, 0.02]; }}; }} {} );)",
            bubble
        );
    };
    const auto open = renderScene(scene(""));
    const auto covered = renderScene(scene(
        R"(, { type = "sphere"; center = [0.0, 1.5, -1.0]; radius = 1.4;
               material = { type = "glass"; thin = true; refractiveIndex = 1.0; }; })"
    ));

    auto difference = 0.0F;

    for (std::size_t pixel = 0; pixel < open.pixels.size(); ++pixel)
    {
        difference += std::abs(luminance(open.pixels[pixel]) - luminance(covered.pixels[pixel]));
    }

    EXPECT_LT(
        difference / static_cast<float>(open.pixels.size()), 0.1F * luminance(averageOf(open))
    );
}

TEST_P(
    DeviceTest, AdaptiveSamplingStopsEarlyWithoutChangingTheResult
)
{
    auto scene = sceneFrom(std::string(mixedScene));
    scene.settings.samples = 2048;
    scene.settings.noiseThreshold = 0.2F;
    const auto settings = scene.settings;
    const auto camera = scene.camera;
    const auto device = raytracer::createDevice(
        std::make_shared<const raytracer::PreparedScene>(
            raytracer::PreparedScene::from(std::move(scene))
        ),
        {.kind = GetParam()}
    );
    ASSERT_TRUE(device);

    raytracer::Renderer renderer(**device, settings);
    renderer.start(camera, settings.size);

    while (!renderer.isDone())
    {
        renderer.advance(std::chrono::milliseconds(100));
    }

    EXPECT_LT(renderer.samples(), 2048);
    EXPECT_DOUBLE_EQ(renderer.progress(), 1);
}

INSTANTIATE_TEST_SUITE_P(
    Devices,
    DeviceTest,
    testing::Values(DeviceKind::Cpu, DeviceKind::Gpu),
    [](const auto& test) -> std::string { return test.param == DeviceKind::Cpu ? "Cpu" : "Gpu"; }
);

TEST(
    RenderTest, CpuAndGpuAgree
)
{
    if (!hasGpu())
    {
        GTEST_SKIP() << "no GPU";
    }

    const auto cpu = render(sceneFrom(std::string(mixedScene)), DeviceKind::Cpu);
    const auto gpu = render(sceneFrom(std::string(mixedScene)), DeviceKind::Gpu);
    constexpr auto block = 8;

    expectNear(averageOf(cpu), averageOf(gpu), 0.01F);

    for (auto top = 0; top < cpu.size.height; top += block)
    {
        for (auto left = 0; left < cpu.size.width; left += block)
        {
            Vec3 gap;

            for (auto pixel = 0; pixel < block * block; ++pixel)
            {
                const auto x = left + (pixel % block);
                const auto y = top + (pixel / block);
                gap += minimum(cpu[x, y], Vec3{1}) - minimum(gpu[x, y], Vec3{1});
            }

            EXPECT_LT(largestMagnitude(gap / (block * block)), 0.05F) << left << ", " << top;
        }
    }
}
