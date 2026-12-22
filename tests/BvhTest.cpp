#include "Support.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <limits>
#include <optional>
#include <string>
#include <utility>

using raytracer::CpuBvh;
using raytracer::Facet;
using raytracer::FacetKind;
using raytracer::Ray;
using raytracer::Scene;
using raytracer::ShapeKind;
using raytracer::Transform;

namespace
{

auto distanceTo(
    const Facet& facet, const Ray& ray
) -> std::optional<float>
{
    const auto normal = cross(facet.edge1, facet.edge2);
    const auto distance = dot(facet.origin - ray.origin, normal) / dot(ray.direction, normal);
    const auto offset = ray.at(distance) - facet.origin;
    const auto scale = 1 / dot(normal, normal);
    const auto u = dot(cross(offset, facet.edge2), normal) * scale;
    const auto v = dot(cross(facet.edge1, offset), normal) * scale;
    const auto limit = facet.kind == FacetKind::Quad ? std::max(u, v) : u + v;

    return distance > 0 && u >= 0 && v >= 0 && limit <= 1 ? std::optional(distance) : std::nullopt;
}

auto nearestByBruteForce(
    const Scene& scene, const Ray& ray
) -> float
{
    auto nearest = std::numeric_limits<float>::infinity();

    for (const auto& facet : scene.facets)
    {
        nearest = std::min(nearest, distanceTo(facet, ray).value_or(nearest));
    }

    for (const auto& shape : scene.shapes)
    {
        nearest = std::min(nearest, intersectShape(shape, ray, nearest));
    }

    return nearest;
}

auto randomScene(
    int facets, int shapes
) -> Scene
{
    Random random;
    Scene scene;

    for (auto index = 0; index < facets; ++index)
    {
        scene.facets.push_back({
            .origin = random.vector(-10, 10),
            .edge1 = random.vector(-2, 2),
            .edge2 = random.vector(-2, 2),
            .kind = index % 3 == 0 ? FacetKind::Quad : FacetKind::Triangle,
        });
        scene.facetAttributes.emplace_back();
    }

    for (auto index = 0; index < shapes; ++index)
    {
        const auto kind = static_cast<ShapeKind>(index % 6);
        const auto toWorld = Transform::translate(random.vector(-10, 10)) *
                             Transform::rotate(random.vector(-1, 1), random.number(0, 360)) *
                             Transform::scale(random.vector(0.1F, 1.5F));
        scene.shapes.push_back({
            .toWorld = toWorld,
            .toObject = toWorld.inverse(),
            .kind = kind,
            .tubeRadius = kind == ShapeKind::Torus ? 0.3F : 0,
        });
    }

    return scene;
}

class TraversalTest : public testing::TestWithParam<raytracer::Traversal>
{
};

} // namespace

TEST_P(
    TraversalTest, FindsTheSameHitsAsBruteForce
)
{
    for (const auto& [facets, shapes] : {std::pair{1, 0}, {0, 1}, {9, 0}, {400, 0}, {150, 24}})
    {
        const auto scene = randomScene(facets, shapes);
        const auto bvh = CpuBvh::from(scene);
        Random random;

        for (auto round = 0; round < 1500; ++round)
        {
            const auto ray = random.ray(15);
            const auto expected = nearestByBruteForce(scene, ray);
            const auto hit = GetParam().closest(bvh, ray);

            ASSERT_EQ(hit.isMiss(), std::isinf(expected)) << facets << " facets, ray " << round;

            if (!hit.isMiss())
            {
                ASSERT_NEAR(hit.distance, expected, expected * 2e-4F);
                EXPECT_TRUE(GetParam().isOccluded(bvh, ray, expected * 1.01F));
                EXPECT_FALSE(GetParam().isOccluded(bvh, ray, expected * 0.99F));
            }
        }
    }
}

TEST_P(
    TraversalTest, HitsFlatScenesAlongTheirAxes
)
{
    Scene scene;
    scene.facets.push_back(
        {.origin = {-1, 0, -1}, .edge1 = {2, 0, 0}, .edge2 = {0, 0, 2}, .kind = FacetKind::Quad}
    );
    scene.facetAttributes.emplace_back();
    const auto bvh = CpuBvh::from(scene);

    const auto hit = GetParam().closest(bvh, {.origin = {0, 5, 0}, .direction = {0, -1, 0}});
    EXPECT_FLOAT_EQ(hit.distance, 5);
    EXPECT_FLOAT_EQ(hit.position.x, 0.5F);

    EXPECT_TRUE(GetParam().closest(bvh, {.origin = {5, 5, 0}, .direction = {0, -1, 0}}).isMiss());
}

TEST_P(
    TraversalTest, HandlesManyFacetsAtTheSamePlace
)
{
    Scene scene;
    scene.facets.assign(3000, {.origin = {}, .edge1 = {1, 0, 0}, .edge2 = {0, 1, 0}});
    scene.facetAttributes.resize(3000);
    const auto bvh = CpuBvh::from(scene);

    const auto hit = GetParam().closest(bvh, {.origin = {0.2F, 0.2F, 3}, .direction = {0, 0, -1}});
    EXPECT_FLOAT_EQ(hit.distance, 3);
}

INSTANTIATE_TEST_SUITE_P(
    InstructionSets,
    TraversalTest,
    testing::ValuesIn(raytracer::supportedTraversals()),
    [](const auto& test) -> std::string {
        std::string name = test.param.name;
        std::erase_if(name, [](char letter) -> bool { return letter == '-' || letter == ' '; });
        return name;
    }
);
