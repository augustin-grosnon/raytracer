#include "Support.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Scene/SceneWriter.hpp"
#include "raytracer/Scene/Waves.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>

using raytracer::MaterialKind;
using raytracer::Vec3;

TEST(
    LiquidTest, KeepsItsColorAfterItsDistance
)
{
    const auto prepared = raytracer::PreparedScene::from(sceneFrom(
        R"(objects = ( { type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0;
                         material = { type = "liquid"; color = [0.5, 0.25, 1.0]; distance = 2.0;
                                      cloudiness = 3.0; }; },
                       { type = "sphere"; center = [3.0, 0.0, 0.0]; radius = 1.0;
                         material = { type = "glass"; }; } );)"
    ));
    const auto& scene = prepared.scene;
    ASSERT_EQ(scene.media.size(), 1);
    EXPECT_EQ(scene.shapes[0].medium, 0);
    EXPECT_EQ(scene.shapes[1].medium, raytracer::none);

    const auto& medium = scene.media[0];
    EXPECT_FLOAT_EQ(medium.density, 3);
    EXPECT_NEAR(std::exp(-medium.absorption.x * 2), 0.5F, 1e-5F);
    EXPECT_NEAR(std::exp(-medium.absorption.y * 2), 0.25F, 1e-5F);
    EXPECT_NEAR(std::exp(-medium.absorption.z * 2), 1, 1e-5F);
    expectNear(scene.textures[scene.materials[0].texture].color, Vec3{1}, 0);
}

TEST(
    LiquidTest, ReadsBackWhatTheWindowSaves
)
{
    const auto base = writeFile(
        "liquids.cfg",
        R"(materials = {
               wine = { type = "liquid"; color = [0.6, 0.1, 0.2]; distance = 0.5; cloudiness = 0.2; };
               pan = { type = "copper"; roughness = 0.3; brushed = 0.7; strokes = [1.0, 0.0, 0.0]; };
               leaf = { type = "paper"; through = 0.3; };
               cloth = { type = "velvet"; };
           };
           objects = (
               { type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0; material = "wine"; },
               { type = "sphere"; center = [3.0, 0.0, 0.0]; radius = 1.0; material = "pan"; },
               { type = "sphere"; center = [6.0, 0.0, 0.0]; radius = 1.0; material = "leaf"; },
               { type = "sphere"; center = [9.0, 0.0, 0.0]; radius = 1.0; material = "cloth"; }
           );)"
    );
    const auto loaded = raytracer::loadScene(base).value();
    const auto text = raytracer::sceneText(
        base, base.parent_path(), loaded.scene, loaded.source, std::array{0U, 1U, 2U, 3U}
    );
    const auto result = raytracer::loadScene(writeFile("liquids-saved.cfg", text));
    ASSERT_TRUE(result) << result.error().message;
    const auto& scene = result->scene;
    const auto material = [&](std::size_t shape) -> const raytracer::Material& {
        return scene.materials[scene.shapes[shape].material];
    };

    EXPECT_TRUE(isLiquid(material(0)));
    EXPECT_FLOAT_EQ(material(0).refractiveIndex, 1.33F);
    EXPECT_FLOAT_EQ(material(0).clearDistance, 0.5F);
    EXPECT_FLOAT_EQ(material(0).cloudiness, 0.2F);
    expectNear(scene.textures[material(0).texture].color, {0.6F, 0.1F, 0.2F}, 1e-5F);

    EXPECT_EQ(material(1).kind, MaterialKind::Metal);
    EXPECT_FLOAT_EQ(material(1).brushed, 0.7F);
    expectNear(material(1).strokes, {1, 0, 0}, 0);
    expectNear(scene.textures[material(1).texture].color, {0.96F, 0.64F, 0.54F}, 1e-5F);

    EXPECT_EQ(material(2).kind, MaterialKind::Paper);
    EXPECT_FLOAT_EQ(material(2).through, 0.3F);
    EXPECT_EQ(material(3).kind, MaterialKind::Velvet);
    EXPECT_FLOAT_EQ(material(3).roughness, 0.3F);
}

TEST(
    WavesTest, AreClosedWithTheRequestedHeight
)
{
    const auto mesh = raytracer::wavesMesh({-4, 0, -3}, {4, 2, 3}, {.height = 0.2F, .length = 1});
    Vec3 total;
    auto squares = 0.0;
    auto count = 0.0;

    for (auto index = std::size_t{0}; index < mesh.facets.size(); ++index)
    {
        const auto& facet = mesh.facets[index];
        const auto area = cross(facet.edge1, facet.edge2);
        total += area * (facet.kind == raytracer::FacetKind::Quad ? 1.0F : 0.5F);

        if (const auto& normal = mesh.attributes[index].normals[0]; normal.y > 0)
        {
            EXPECT_GT(dot(normalize(area), normal), 0.85F);
            squares += std::pow(facet.origin.y - 2, 2);
            ++count;
        }
    }

    expectNear(total, {}, 0.1F);
    EXPECT_NEAR(4 * std::sqrt(squares / count), 0.2, 0.05);
}
