#include "raytracer/Scene/Mesh.hpp"

#include "Support.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <gtest/gtest.h>
#include <string>
#include <string_view>

using raytracer::loadMesh;

TEST(
    MeshTest, SplitsPolygonsIntoTriangles
)
{
    const auto mesh = loadMesh(
        writeFile(
            "quad.obj", "# comment\r\nv 0 0 0\r\nv 1 0 0\r\nv 1 1 0\r\nv 0 1 0\r\nf 1 2 3 4\r\n"
        ),
        false
    );

    ASSERT_TRUE(mesh);
    ASSERT_EQ(mesh->facets.size(), 2);
    expectNear(mesh->facets[1].edge1, {1, 1, 0}, 0);
    expectNear(mesh->facets[1].edge2, {0, 1, 0}, 0);
}

TEST(
    MeshTest, ReadsCornersWithUvsNormalsAndNegativeIndices
)
{
    const auto mesh = loadMesh(
        writeFile(
            "corners.obj",
            "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0.5 0.25\nvn 0 0 1\nf 1/1/1 2/1/1 3/1/1\nf -3//-1 "
            "-2//-1 -1//-1\n"
        ),
        false
    );

    ASSERT_TRUE(mesh);
    ASSERT_EQ(mesh->facets.size(), 2);
    EXPECT_FLOAT_EQ(mesh->attributes[0].uvs[2].y, 0.25F);
    expectNear(mesh->attributes[1].normals[0], {0, 0, 1}, 0);
    expectNear(mesh->facets[1].edge2, {0, 1, 0}, 0);
}

TEST(
    MeshTest, SmoothsNormalsAcrossSharedCorners
)
{
    const auto mesh = loadMesh(
        writeFile("roof.obj", "v 0 1 0\nv 0 1 1\nv -1 0 0\nv 1 0 0\nf 1 3 2\nf 1 2 4\n"), true
    );

    ASSERT_TRUE(mesh);
    expectNear(mesh->attributes[0].normals[0], {0, 1, 0}, 1e-6F);
}

TEST(
    MeshTest, SmoothsNormalsAcrossRepeatedPositions
)
{
    const auto mesh = loadMesh(
        writeFile(
            "seam.obj", "v 0 1 0\nv 0 1 1\nv -1 0 0\nv 0 1 0\nv 0 1 1\nv 1 0 0\nf 1 3 2\nf 4 5 6\n"
        ),
        true
    );

    ASSERT_TRUE(mesh);
    expectNear(mesh->attributes[0].normals[0], {0, 1, 0}, 1e-6F);
    expectNear(mesh->attributes[1].normals[0], {0, 1, 0}, 1e-6F);
}

TEST(
    MeshTest, ReportsTheInvalidLine
)
{
    for (const std::string_view line : {"f 1 2 9", "f 1 2", "v 1 x 3", "f 0 1 2"})
    {
        const auto mesh = loadMesh(
            writeFile("broken.obj", std::string("v 0 0 0\nv 1 0 0\n") + std::string(line)), false
        );

        ASSERT_FALSE(mesh) << line;
        EXPECT_TRUE(mesh.error().message.ends_with("broken.obj:3: invalid OBJ line")) << line;
    }

    EXPECT_FALSE(loadMesh("missing.obj", false));
}
