#include "raytracer/Scene/SceneLoader.hpp"

#include "Support.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneWriter.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/Sky.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

using raytracer::MaterialKind;
using raytracer::ShapeKind;
using raytracer::TextureKind;

namespace
{

constexpr std::string_view sphere =
    R"({ type = "sphere"; center = [1.0, 2.0, 3.0]; radius = 2.0; material = { type = "metal"; }; })";

auto withObject(
    std::string_view object
) -> std::string
{
    return std::format("objects = ( {} );", object);
}

auto transformedQuad(
    std::string_view transforms
) -> raytracer::Facet
{
    return sceneFrom(withObject(
                         std::format(
                             R"({{ type = "quad"; corner = [0.0, 0.0, 0.0]; u = [2.0, 0.0, 0.0];
                               v = [0.0, 2.0, 0.0]; material = {{ type = "diffuse"; }}; {} }})",
                             transforms
                         )
                     ))
        .facets.front();
}

} // namespace

TEST(
    SceneLoaderTest, ReadsSettingsCameraAndMaterials
)
{
    const auto scene = sceneFrom(
        R"(image = { width = 320; height = 200; samples = 7; depth = 3; noiseThreshold = 0.05;
                     denoise = true; exposure = -1.0; toneMapping = "aces"; };
           camera = { position = [1, 2, 3]; target = [0.0, 0.0, 0.0]; fieldOfView = 55; };
           environment = { color = [0.1, 0.2, 0.3]; };
           materials = { gold = { type = "metal"; color = [1.0, 0.8, 0.3]; roughness = 0.2; }; };
           objects = ( { type = "sphere"; center = [0, 0, 0]; radius = 1; material = "gold"; } );)"
    );

    EXPECT_EQ(scene.settings.size, (raytracer::Extent{.width = 320, .height = 200}));
    EXPECT_EQ(scene.settings.samples, 7);
    EXPECT_EQ(scene.settings.depth, 3);
    EXPECT_TRUE(scene.settings.denoise);
    EXPECT_EQ(scene.settings.display.toneMapping, raytracer::Display::ToneMapping::Aces);
    expectNear(scene.camera.position, {1, 2, 3}, 0);
    expectNear(scene.environment.color, {0.1F, 0.2F, 0.3F}, 1e-6F);

    const auto& material = scene.materials.at(scene.shapes.at(0).material);
    EXPECT_EQ(material.kind, MaterialKind::Metal);
    EXPECT_FLOAT_EQ(material.roughness, 0.2F);
    expectNear(scene.textures.at(material.texture).color, {1, 0.8F, 0.3F}, 1e-6F);
}

TEST(
    SceneLoaderTest, ReadsNestedTextures
)
{
    const auto scene = sceneFrom(withObject(
        R"({ type = "infiniteCone"; center = [0.0, 0.0, 0.0]; material = { type = "diffuse";
             texture = { type = "checker"; size = 4.0; even = [1.0, 0.0, 0.0];
                         odd = { type = "marble"; frequency = 3.0; }; }; }; })"
    ));

    const auto& checker = scene.textures.at(scene.materials.at(0).texture);
    EXPECT_EQ(checker.kind, TextureKind::Checker);
    EXPECT_FLOAT_EQ(checker.frequency, 0.25F);
    EXPECT_EQ(scene.textures.at(checker.odd).kind, TextureKind::Marble);
    EXPECT_EQ(scene.shapes.at(0).kind, ShapeKind::InfiniteCone);
}

TEST(
    SceneLoaderTest, KeepsMediumWithoutMaterialInvisible
)
{
    const auto scene = sceneFrom(withObject(
        R"({ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0; medium = { density = 0.5; }; })"
    ));

    EXPECT_EQ(scene.materials.at(scene.shapes.at(0).material).kind, MaterialKind::Boundary);
    EXPECT_FLOAT_EQ(scene.media.at(0).density, 0.5F);
}

TEST(
    SceneLoaderTest, TransformsAroundTheCenter
)
{
    const auto rotated = transformedQuad(R"(transforms = ( { rotate = 90.0; axis = "z"; } );)");
    expectNear(rotated.origin, {2, 0, 0}, 1e-6F);
    expectNear(rotated.edge1, {0, 2, 0}, 1e-6F);

    const auto moved =
        transformedQuad("transforms = ( { translate = [10.0, 0.0, 0.0]; }, { scale = 2.0; } );");
    expectNear(moved.origin, {9, -1, 0}, 1e-6F);

    const auto pivoted =
        transformedQuad("pivot = [0.0, 0.0, 0.0]; transforms = ( { scale = [3.0, 1.0, 1.0]; } );");
    expectNear(pivoted.origin, {0, 0, 0}, 1e-6F);
    expectNear(pivoted.edge1, {6, 0, 0}, 1e-6F);

    const auto sheared =
        transformedQuad(R"(transforms = ( { shear = [1.0, 0.0, 0.0]; axis = "y"; } );)");
    expectNear(sheared.origin, {-1, 0, 0}, 1e-6F);
    expectNear(sheared.edge2, {2, 2, 0}, 1e-6F);
}

TEST(
    SceneLoaderTest, KeepsMirroredFacetsFacingOut
)
{
    const auto mirrored = transformedQuad("transforms = ( { scale = [-1.0, 1.0, 1.0]; } );");

    EXPECT_GT(cross(mirrored.edge1, mirrored.edge2).z, 0);
}

TEST(
    SceneLoaderTest, IncludedFilesAreOverridden
)
{
    const auto included = writeFile("base.cfg", R"(image = { width = 10; height = 20; };
        materials = { shared = { type = "glass"; }; };)");
    const auto path = writeFile(
        "scene.cfg",
        R"(include = ["base.cfg"]; image = { width = 30; };
           objects = ( { type = "sphere"; center = [0, 0, 0]; radius = 1; material = "shared"; } );)"
    );
    const auto loaded = raytracer::loadScene(path);

    ASSERT_TRUE(loaded) << loaded.error().message;
    EXPECT_EQ(loaded->scene.settings.size, (raytracer::Extent{.width = 30, .height = 20}));
    EXPECT_EQ(loaded->files.size(), 2);
    EXPECT_TRUE(std::ranges::contains(loaded->files, included));
}

TEST(
    SceneLoaderTest, ExplainsErrors
)
{
    const auto expectError = [](const std::string& scene, std::string_view expected) -> void {
        EXPECT_EQ(errorFrom(scene), expected) << scene;
    };

    expectError("image = {};", "scene.cfg: the scene has no objects");
    expectError("image = { width 3 };", "scene.cfg:1: syntax error");
    expectError(
        R"(objects = ( { type = "sphere"; center = [0, 0, 0]; radius = 1;
                         material = { type = "diffuse"; }; } );
           placements = { box-1 = { turn = 3; }; };)",
        "scene.cfg:3: no object is named \"box-1\""
    );
    expectError("\nimage = { size = 3; };", "scene.cfg:2: unknown setting \"size\"");
    expectError("image = { width = 0; };", "scene.cfg:1: expected a whole number above 0");
    expectError(
        "camera = { up = [0.0, 1.0]; };",
        "scene.cfg:1: expected three numbers, like [0.0, 1.0, 0.0]"
    );
    expectError("camera = { up = [0.0, 0.0, 0.0]; };", "scene.cfg:1: the up vector cannot be 0");
    expectError(
        "camera = { position = [0, 0, 0]; };",
        "scene.cfg:1: the camera position and target are the same"
    );
    expectError("include = [\"nowhere.cfg\"];", "scene.cfg:1: file not found: nowhere.cfg");
    expectError("include = [\"scene.cfg\"];", "scene.cfg: included more than once");
    expectError("materials = 3;", "scene.cfg:1: expected a group between braces");
    expectError("objects = 3;", "scene.cfg:1: expected a list between parentheses");
    expectError(withObject("{ }"), "scene.cfg:1: missing setting \"type\"");
    expectError(withObject(R"({ type = "blob"; })"), "scene.cfg:1: unknown object type \"blob\"");
    expectError(
        withObject(R"({ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = -1.0; })"),
        "scene.cfg:1: expected a number above 0"
    );
    expectError(
        withObject(R"({ type = "box"; radius = 1.0; })"),
        "scene.cfg:1: unknown setting \"radius\" for a box"
    );
    expectError(
        withObject(
            R"({ type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0; material = "gold"; })"
        ),
        "scene.cfg:1: unknown material \"gold\""
    );
    expectError(
        withObject(
            R"({ type = "infiniteCone"; center = [0.0, 0.0, 0.0]; material = { type = "wood"; }; })"
        ),
        "scene.cfg:1: unknown value \"wood\""
    );
    EXPECT_EQ(raytracer::loadScene("nowhere.cfg").error().message, "Cannot read scene nowhere.cfg");
}

TEST(
    SceneLoaderTest, ReplacesTheMaterialsOfIncludedFiles
)
{
    const auto included = writeFile("ball.inc", R"(materials = { paint = { type = "diffuse"; }; };
        objects = ( { type = "sphere"; center = [0, 0, 0]; radius = 1; material = "paint"; } );)");
    const auto scene =
        sceneFrom(R"(include = ["ball.inc"]; materials = { paint = { type = "metal"; }; };)");
    ASSERT_TRUE(std::filesystem::exists(included));

    EXPECT_EQ(scene.materials.at(scene.shapes.at(0).material).kind, MaterialKind::Metal);
}

TEST(
    SceneLoaderTest, LoadsEveryScene
)
{
    const auto folder = std::filesystem::path(PROJECT_DIRECTORY) / "scenes";
    auto count = 0;

    for (const auto& file : std::filesystem::recursive_directory_iterator(folder))
    {
        if (file.path().extension() != ".cfg")
        {
            continue;
        }

        const auto loaded = raytracer::loadScene(file.path());
        EXPECT_TRUE(loaded) << loaded.error().message;
        ++count;
    }

    EXPECT_GT(count, 40);
}

TEST(
    SceneLoaderTest, PlacesObjectsByName
)
{
    const auto file = writeFile(
        "scene.cfg",
        R"(materials = { white = { type = "diffuse"; }; };
           objects = (
               { type = "sphere"; center = [1.0, 0.0, 0.0]; radius = 1.0; material = "white"; },
               { type = "box"; from = [0.0, 0.0, 0.0]; to = [2.0, 2.0, 2.0]; material = "white"; }
           );
           placements = { box-2 = { move = [0.0, 1.0, 0.0]; size = 0.5; }; };)"
    );
    const auto loaded = raytracer::loadScene(file);
    ASSERT_TRUE(loaded) << loaded.error().message;
    const auto& [scene, source, _] = *loaded;

    raytracer::Bounds bounds;

    for (const auto& facet : scene.facets)
    {
        bounds.grow(facet.bounds());
    }

    expectNear(bounds.lower, {0.5F, 1.5F, 0.5F}, 1e-5F);
    expectNear(bounds.upper, {1.5F, 2.5F, 1.5F}, 1e-5F);
    expectNear(scene.shapes.at(0).toWorld.point({}), {1, 0, 0}, 1e-5F);
}

TEST(
    SceneLoaderTest, CopiesAndRemovesObjects
)
{
    const auto scene = sceneFrom(
        R"(objects = (
               { type = "sphere"; center = [1.0, 0.0, 0.0]; radius = 1.0; material = { type = "metal"; }; },
               { type = "box"; from = [0.0, 0.0, 0.0]; to = [2.0, 2.0, 2.0]; material = { type = "glass"; }; },
               { type = "copy"; of = "sphere-1"; },
               { type = "copy"; of = "box-2"; }
           );
           placements = { sphere-1 = { removed = true; }; copy-3 = { move = [0.0, 5.0, 0.0]; }; };)"
    );

    ASSERT_EQ(scene.shapes.size(), 1);
    expectNear(scene.shapes[0].toWorld.point({}), {1, 5, 0}, 1e-5F);
    EXPECT_EQ(scene.materials[scene.shapes[0].material].kind, MaterialKind::Metal);
    EXPECT_EQ(scene.facets.size(), 12);
    EXPECT_EQ(scene.objects[3].first, 6);
    EXPECT_EQ(scene.objects[3].name, "copy-4");

    EXPECT_EQ(
        errorFrom(withObject(R"({ type = "copy"; of = "box-1"; })")),
        "scene.cfg:1: no object is named \"box-1\""
    );
}

TEST(
    SceneWriterTest, KeepsAddedCopiedAndRemovedObjects
)
{
    const auto base = writeFile("base.cfg", withObject(sphere));
    auto edited = raytracer::loadScene(base).value();
    auto& [scene, source, files] = edited;

    const auto added = raytracer::addObject(
        scene,
        source,
        R"({ type = "box"; from = [0.0, 0.0, 0.0]; to = [1.0, 1.0, 1.0]; material = { type = "diffuse"; }; })"
    );
    ASSERT_TRUE(added) << added.error().message;
    ASSERT_TRUE(raytracer::addObject(scene, source, R"({ type = "copy"; of = "box-2"; })"));
    EXPECT_EQ(scene.facets.size(), 12);
    EXPECT_FALSE(raytracer::addObject(scene, source, R"({ type = "copy"; of = "box-9"; })"));
    EXPECT_EQ(scene.objects.size(), 3);

    const auto box = source.original.materialOf(scene.objects[1]);
    scene.materials[box].kind = MaterialKind::Metal;
    scene.objects[0].isRemoved = true;
    scene.objects[2].isPlaced = true;
    scene.objects[2].placement.move = {4, 0, 0};

    const auto text =
        raytracer::sceneText(base, base.parent_path(), scene, source, std::array{box});
    const auto result = raytracer::loadScene(writeFile("edited.cfg", text));
    ASSERT_TRUE(result) << result.error().message;
    const auto& read = result->scene;

    EXPECT_TRUE(read.shapes.empty());
    ASSERT_EQ(read.facets.size(), 12);
    EXPECT_EQ(read.materials[read.facetAttributes[0].material].kind, MaterialKind::Metal);
    EXPECT_EQ(read.facetAttributes[6].material, read.facetAttributes[0].material);
    expectNear(read.facets[6].origin, read.facets[0].origin + raytracer::Vec3{4, 0, 0}, 1e-5F);
}

TEST(
    SceneWriterTest, WritesWhatTheLoaderReads
)
{
    const auto base = writeFile(
        "base.cfg",
        R"(materials = { red = { type = "diffuse"; color = [1.0, 0.0, 0.0]; }; };
           objects = (
               { type = "sphere"; center = [0.0, 0.0, 0.0]; radius = 1.0; material = "red"; },
               { type = "sphere"; center = [3.0, 0.0, 0.0]; radius = 1.0;
                 material = { type = "diffuse"; }; }
           );)"
    );
    auto edited = raytracer::loadScene(base).value();
    auto& [scene, source, files] = edited;
    ASSERT_EQ(source.materialNames, (std::vector<std::string>{"red", "sphere-2"}));

    scene.settings.samples = 9;
    scene.settings.display.exposure = 1;
    scene.camera.position = {1, 0.5F, 7};
    scene.camera.blades = 6;
    source.sky = raytracer::Sky{.sunHeight = 12};
    scene.materials[1].kind = MaterialKind::Glass;
    scene.materials[1].dispersion = 0.1F;
    scene.materials[1].filmThickness = 300;
    scene.textures.push_back({.kind = TextureKind::Checker, .frequency = 2, .even = 0, .odd = 1});
    scene.materials[1].texture = static_cast<std::uint32_t>(scene.textures.size() - 1);

    scene.objects[1].isPlaced = true;
    scene.objects[1].placement = {.move = {0, 2, 0}, .turn = 90, .size = 2};

    const auto folder = base.parent_path() / "saved";
    const auto text = raytracer::sceneText(base, folder, scene, source, std::array{1U});
    const auto file = writeFile("saved/edited.cfg", text);
    const auto result = raytracer::loadScene(file);
    ASSERT_TRUE(result) << result.error().message;
    const auto& read = result->scene;

    EXPECT_EQ(read.settings.samples, 9);
    EXPECT_FLOAT_EQ(read.settings.display.exposure, 1);
    expectNear(read.camera.position, scene.camera.position, 1e-5F);
    EXPECT_EQ(read.camera.blades, 6);
    EXPECT_FLOAT_EQ(result->source.sky.value_or(raytracer::Sky{}).sunHeight, 12);

    expectNear(read.shapes[1].toWorld.point({}), {3, 2, 0}, 1e-5F);
    expectNear(read.shapes[1].toWorld.vector({1, 0, 0}), {0, 0, -2}, 1e-5F);

    const auto& glass = read.materials[read.shapes[1].material];
    EXPECT_EQ(read.materials[read.shapes[0].material].kind, MaterialKind::Diffuse);
    EXPECT_EQ(glass.kind, MaterialKind::Glass);
    EXPECT_FLOAT_EQ(glass.dispersion, 0.1F);
    EXPECT_FLOAT_EQ(glass.filmThickness, 300);
    EXPECT_EQ(read.textures[glass.texture].kind, TextureKind::Checker);
    EXPECT_FLOAT_EQ(read.textures[glass.texture].frequency, 2);
}
