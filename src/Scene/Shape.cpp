#include "raytracer/Scene/Shape.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cmath>
#include <cstddef>

namespace raytracer
{

auto Shape::isBounded() const -> bool
{
    return kind != ShapeKind::InfiniteCylinder && kind != ShapeKind::InfiniteCone;
}

auto Shape::bounds() const -> Bounds
{
    const auto box = [this](const Vec3& lower, const Vec3& upper) -> Bounds {
        const auto center = toWorld.point((lower + upper) * 0.5F);
        const auto half = (upper - lower) * 0.5F;
        const auto reach = [&](std::size_t axis) -> float {
            return std::abs(toWorld.x[axis] * half.x) + std::abs(toWorld.y[axis] * half.y) +
                   std::abs(toWorld.z[axis] * half.z);
        };
        const Vec3 extent{reach(0), reach(1), reach(2)};
        return {.lower = center - extent, .upper = center + extent};
    };

    switch (kind)
    {
    case ShapeKind::Sphere: {
        const auto reach = [this](std::size_t axis) -> float {
            return length({toWorld.x[axis], toWorld.y[axis], toWorld.z[axis]});
        };
        const Vec3 extent{reach(0), reach(1), reach(2)};
        return {.lower = toWorld.translation - extent, .upper = toWorld.translation + extent};
    }

    case ShapeKind::Cylinder:
    case ShapeKind::Cone:
        return box({-1, 0, -1}, {1, 1, 1});

    case ShapeKind::Torus: {
        const auto reach = 1 + tubeRadius;
        return box({-reach, -reach, -tubeRadius}, {reach, reach, tubeRadius});
    }

    case ShapeKind::InfiniteCylinder:
    case ShapeKind::InfiniteCone:
        break;
    }

    return {};
}

} // namespace raytracer
