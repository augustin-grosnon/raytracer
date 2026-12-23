#include "Support.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Mesh.hpp"

#include <gtest/gtest.h>
#include <string_view>

namespace
{

// * one triangle, (0 0 0) (1 0 0) (0 1 0), used by two nodes. The second one is mirrored.
constexpr std::string_view triangles = R"({
    "asset": { "version": "2.0" },
    "scene": 0,
    "scenes": [{ "nodes": [0] }],
    "nodes": [
        { "mesh": 0, "translation": [0, 5, 0], "children": [1] },
        { "mesh": 1, "scale": [-2, 1, 1] }
    ],
    "meshes": [
        { "primitives": [{ "attributes": { "POSITION": 0 }, "material": 0 }] },
        { "primitives": [{ "attributes": { "POSITION": 0 } }] }
    ],
    "materials": [
        { "pbrMetallicRoughness": { "baseColorFactor": [1, 0.5, 0, 1], "roughnessFactor": 0.25 } }
    ],
    "buffers": [{
        "byteLength": 36,
        "uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAA"
    }],
    "bufferViews": [{ "buffer": 0, "byteLength": 36 }],
    "accessors": [{
        "bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3",
        "min": [0, 0, 0], "max": [1, 1, 0]
    }]
})";

} // namespace

TEST(
    GltfTest, ReadsNodesAndMaterials
)
{
    const auto mesh = raytracer::loadMesh(writeFile("triangles.gltf", triangles), false);
    ASSERT_TRUE(mesh) << mesh.error().message;
    ASSERT_EQ(mesh->facets.size(), 2);
    ASSERT_EQ(mesh->materials.size(), 2);

    expectNear(mesh->facets[0].origin, {0, 5, 0}, 1e-6F);
    expectNear(mesh->facets[0].edge1, {1, 0, 0}, 1e-6F);
    EXPECT_EQ(mesh->attributes[0].material, 0);
    EXPECT_EQ(mesh->materials[0].material.kind, raytracer::MaterialKind::Metal);
    EXPECT_FLOAT_EQ(mesh->materials[0].material.roughness, 0.25F);
    expectNear(mesh->materials[0].color, {1, 0.5F, 0}, 1e-6F);

    expectNear(mesh->facets[1].edge1, {0, 1, 0}, 1e-6F);
    expectNear(mesh->facets[1].edge2, {-2, 0, 0}, 1e-6F);
    EXPECT_EQ(mesh->attributes[1].material, 1);
}

TEST(
    GltfTest, NamesAndReplacesItsMaterials
)
{
    const auto file = writeFile("triangles.gltf", triangles);
    const auto scene = sceneFrom(
        R"(materials = { mesh-1-2 = { type = "glass"; }; };
           objects = ( { type = "mesh"; path = ")" +
        file.string() + R"("; } );)"
    );

    ASSERT_EQ(scene.facetAttributes.size(), 2);
    EXPECT_EQ(
        scene.materials[scene.facetAttributes[0].material].kind, raytracer::MaterialKind::Metal
    );
    EXPECT_EQ(
        scene.materials[scene.facetAttributes[1].material].kind, raytracer::MaterialKind::Glass
    );
}

TEST(
    GltfTest, ReportsDamagedFiles
)
{
    const auto file = writeFile("damaged.gltf", "{ \"asset\": ");
    const auto mesh = raytracer::loadMesh(file, false);
    ASSERT_FALSE(mesh);
    EXPECT_EQ(mesh.error().message, file.string() + ": cannot read this glTF file");
}
