#include "raytracer/Scene/Shape.hpp"

#include "Support.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>
#include <string>

using raytracer::infinity;
using raytracer::Ray;
using raytracer::Shape;
using raytracer::ShapeKind;
using raytracer::Transform;
using raytracer::Vec3;

namespace
{

auto parameterOf(
    ShapeKind kind
) -> float
{
    switch (kind)
    {
    case ShapeKind::Torus:
    case ShapeKind::Moebius:
        return 0.3F;

    case ShapeKind::Menger:
    case ShapeKind::Sierpinski:
        return 3;

    default:
        return 0;
    }
}

auto shapeOf(
    ShapeKind kind, const Transform& toWorld = {}
) -> Shape
{
    return {
        .toWorld = toWorld,
        .toObject = toWorld.inverse(),
        .kind = kind,
        .parameter = parameterOf(kind),
    };
}

struct Expectation
{
    std::string name;
    ShapeKind kind = ShapeKind::Sphere;
    Ray ray;
    float distance = 0;
    Vec3 normal;
};

class ShapeHitTest : public testing::TestWithParam<Expectation>
{
};

class ShapeKindTest : public testing::TestWithParam<ShapeKind>
{
};

} // namespace

TEST_P(
    ShapeHitTest, MatchesTheGeometry
)
{
    const auto& [name, kind, ray, distance, normal] = GetParam();
    const auto shape = shapeOf(kind);
    const auto actual = intersectShape(shape, ray, infinity);

    if (std::isinf(distance))
    {
        EXPECT_TRUE(std::isinf(actual));
        return;
    }

    ASSERT_NEAR(actual, distance, 1e-4F);
    expectNear(shapePointAt(shape, ray.at(actual)).normal, normal, 1e-3F);
}

INSTANTIATE_TEST_SUITE_P(
    Shapes,
    ShapeHitTest,
    testing::Values(
        Expectation{"Sphere", ShapeKind::Sphere, {{0, 0, 5}, {0, 0, -1}}, 4, {0, 0, 1}},
        Expectation{"SphereFromInside", ShapeKind::Sphere, {{}, {1, 0, 0}}, 1, {1, 0, 0}},
        Expectation{"SphereMissed", ShapeKind::Sphere, {{0, 2, 5}, {0, 0, -1}}, infinity, {}},
        Expectation{"SphereBehind", ShapeKind::Sphere, {{0, 0, 5}, {0, 0, 1}}, infinity, {}},
        Expectation{"CylinderSide", ShapeKind::Cylinder, {{5, 0.5F, 0}, {-1, 0, 0}}, 4, {1, 0, 0}},
        Expectation{"CylinderTop", ShapeKind::Cylinder, {{0.5F, 3, 0}, {0, -1, 0}}, 2, {0, 1, 0}},
        Expectation{
            "CylinderBottom", ShapeKind::Cylinder, {{0.5F, -3, 0}, {0, 1, 0}}, 3, {0, -1, 0}},
        Expectation{"CylinderAbove", ShapeKind::Cylinder, {{5, 1.5F, 0}, {-1, 0, 0}}, infinity, {}},
        Expectation{
            "ConeSide",
            ShapeKind::Cone,
            {{5, 0.5F, 0}, {-1, 0, 0}},
            4.5F,
            {0.70710678F, 0.70710678F, 0}},
        Expectation{"ConeBase", ShapeKind::Cone, {{0.5F, -2, 0}, {0, 1, 0}}, 2, {0, -1, 0}},
        Expectation{"ConeAboveTip", ShapeKind::Cone, {{5, 1.5F, 0}, {-1, 0, 0}}, infinity, {}},
        Expectation{"TorusSide", ShapeKind::Torus, {{5, 0, 0}, {-1, 0, 0}}, 3.7F, {1, 0, 0}},
        Expectation{"TorusHole", ShapeKind::Torus, {{0, 0, 5}, {0, 0, -1}}, infinity, {}},
        Expectation{"TorusFromAbove", ShapeKind::Torus, {{1, 0, 5}, {0, 0, -1}}, 4.7F, {0, 0, 1}},
        Expectation{
            "InfiniteCylinder",
            ShapeKind::InfiniteCylinder,
            {{0, 900, 5}, {0, 0, -1}},
            4,
            {0, 0, 1}},
        Expectation{
            "InfiniteCone",
            ShapeKind::InfiniteCone,
            {{5, -2, 0}, {-1, 0, 0}},
            3,
            {0.70710678F, 0.70710678F, 0}},
        Expectation{"MengerFace", ShapeKind::Menger, {{5, 0.97F, 0.97F}, {-1, 0, 0}}, 4, {1, 0, 0}},
        Expectation{"MengerHole", ShapeKind::Menger, {{5, 0, 0}, {-1, 0, 0}}, infinity, {}},
        Expectation{
            "SierpinskiTipThroughTheMiddle",
            ShapeKind::Sierpinski,
            {{-2, -2, -2}, {0.57735027F, 0.57735027F, 0.57735027F}},
            4.90748F,
            {-0.57735027F, -0.57735027F, -0.57735027F}},
        Expectation{"Tanglecube", ShapeKind::Tanglecube, {{0, 0, 5}, {0, 0, -1}}, infinity, {}},
        Expectation{"MoebiusFlatPart", ShapeKind::Moebius, {{1, 3, 0}, {0, -1, 0}}, 3, {0, -1, 0}},
        Expectation{
            "MoebiusUprightPart",
            ShapeKind::Moebius,
            {{-3, 0.1F, 0}, {1, 0, 0}},
            2,
            {0.99875F, 0, -0.04994F}},
        Expectation{"MoebiusMiddle", ShapeKind::Moebius, {{0, 3, 0}, {0, -1, 0}}, infinity, {}}
    ),
    [](const auto& test) -> std::string { return test.param.name; }
);

TEST_P(
    ShapeKindTest, HitsLieOnTheSurfaceOfTransformedShapes
)
{
    const auto toWorld = Transform::translate({1, 2, 3}) * Transform::rotate({1, 1, 0}, 50) *
                         Transform::scale({2, 1, 0.5F});
    const auto shape = shapeOf(GetParam(), toWorld);
    const auto bounds = shape.bounds();
    Random random;
    auto hits = 0;

    for (auto round = 0; round < 2000; ++round)
    {
        auto ray = random.ray(10);
        ray.origin += {1, 2, 3};
        const auto distance = intersectShape(shape, ray, infinity);

        if (std::isinf(distance))
        {
            continue;
        }

        ++hits;
        const auto position = ray.at(distance);
        const auto point = shapePointAt(shape, position);
        ASSERT_LT(length(point.position - position), 2e-3F * (1 + distance));
        ASSERT_NEAR(length(point.normal), 1, 1e-4F);

        if (shape.kind != ShapeKind::Moebius && !contains(shape, ray.origin))
        {
            ASSERT_LT(dot(point.normal, ray.direction), 0.05F);
        }

        if (shape.isBounded())
        {
            for (auto axis = std::size_t{0}; axis < 3; ++axis)
            {
                ASSERT_GE(position[axis], bounds.lower[axis] - 1e-2F);
                ASSERT_LE(position[axis], bounds.upper[axis] + 1e-2F);
            }
        }
    }

    EXPECT_GT(hits, 50);
}

TEST(
    RoundShapeTest, HitsTheSamePointsAsATransformedSphere
)
{
    const auto general = shapeOf(
        ShapeKind::Sphere, Transform::translate({1, 2, 3}) * Transform::scale({1.5F, 1.5F, 1.5F})
    );
    auto round = general;
    round.roundCenter = {1, 2, 3};
    round.roundRadius = 1.5F;
    Random random;

    for (auto index = 0; index < 1000; ++index)
    {
        auto ray = random.ray(5);
        ray.origin += {1, 2, 3};
        const auto expected = intersectShape(general, ray, infinity);
        const auto actual = intersectShape(round, ray, infinity);
        ASSERT_EQ(std::isinf(actual), std::isinf(expected));

        if (!std::isinf(actual))
        {
            ASSERT_NEAR(actual, expected, 1e-4F * (1 + expected));
            const auto point = shapePointAt(round, ray.at(actual), false);
            const auto reference = shapePointAt(general, ray.at(actual));
            expectNear(point.position, reference.position, 1e-4F);
            expectNear(point.normal, reference.normal, 1e-4F);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
    Kinds,
    ShapeKindTest,
    testing::Values(
        ShapeKind::Sphere,
        ShapeKind::Cylinder,
        ShapeKind::Cone,
        ShapeKind::Torus,
        ShapeKind::InfiniteCylinder,
        ShapeKind::InfiniteCone,
        ShapeKind::Menger,
        ShapeKind::Sierpinski,
        ShapeKind::Tanglecube,
        ShapeKind::Moebius
    )
);
