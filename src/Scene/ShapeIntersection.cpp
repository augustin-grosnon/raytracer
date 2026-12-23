#include "raytracer/Scene/ShapeIntersection.hpp"

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Fractal.hpp"
#include "raytracer/Scene/PolynomialShape.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/ShapeSurface.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

struct Roots
{
    float first = infinity;
    float second = infinity;
};

auto solveQuadratic(
    float a, float halfB, float c
) -> Roots
{
    if (std::abs(a) < 1e-12F)
    {
        return {.first = halfB == 0 ? infinity : -c / (2 * halfB)};
    }

    const auto discriminant = (halfB * halfB) - (a * c);

    if (discriminant < 0)
    {
        return {};
    }

    const auto q = -(halfB + std::copysign(std::sqrt(discriminant), halfB));
    const auto first = q / a;
    const auto second = q == 0 ? first : c / q;

    return {.first = std::min(first, second), .second = std::max(first, second)};
}

auto intersectSphere(
    const Ray& ray
) -> float
{
    const auto a = dot(ray.direction, ray.direction);
    const auto b = dot(ray.origin, ray.direction);
    const auto closest = ray.origin - (ray.direction * (b / a));
    const auto discriminant = 1 - dot(closest, closest);

    if (discriminant < 0)
    {
        return infinity;
    }

    const auto q = -(b + std::copysign(std::sqrt(a * discriminant), b));
    const auto first = q / a;
    const auto second = (dot(ray.origin, ray.origin) - 1) / q;
    const auto nearest = std::min(first, second);

    if (nearest > 0)
    {
        return nearest;
    }

    const auto farthest = std::max(first, second);
    return farthest > 0 ? farthest : infinity;
}

class Nearest
{
public:

    explicit Nearest(
        const Ray& ray
    )
        : ray_(ray)
    {
    }

    template <typename Condition>
    auto consider(
        const Roots& roots, const Condition& isInside
    ) -> void
    {
        consider(roots.first, isInside);
        consider(roots.second, isInside);
    }

    template <typename Condition>
    auto consider(
        float distance, const Condition& isInside
    ) -> void
    {
        if (distance > 0 && distance < distance_ && isInside(ray_.at(distance)))
        {
            distance_ = distance;
        }
    }

    [[nodiscard]] auto distance() const -> float
    {
        return distance_;
    }

private:

    Ray ray_;
    float distance_ = infinity;
};

auto isInUnitDisk(
    const Vec3& point
) -> bool
{
    return (point.x * point.x) + (point.z * point.z) <= 1;
}

auto isInUnitHeight(
    const Vec3& point
) -> bool
{
    return point.y >= 0 && point.y <= 1;
}

auto cylinderRoots(
    const Ray& ray
) -> Roots
{
    const auto& [o, d] = ray;

    return solveQuadratic(
        (d.x * d.x) + (d.z * d.z), (o.x * d.x) + (o.z * d.z), (o.x * o.x) + (o.z * o.z) - 1
    );
}

auto coneRoots(
    const Vec3& o, const Vec3& d
) -> Roots
{
    return solveQuadratic(
        (d.x * d.x) + (d.z * d.z) - (d.y * d.y),
        (o.x * d.x) + (o.z * d.z) - (o.y * d.y),
        (o.x * o.x) + (o.z * o.z) - (o.y * o.y)
    );
}

auto intersectCylinder(
    const Ray& ray
) -> float
{
    Nearest nearest(ray);
    nearest.consider(cylinderRoots(ray), isInUnitHeight);
    nearest.consider(-ray.origin.y / ray.direction.y, isInUnitDisk);
    nearest.consider((1 - ray.origin.y) / ray.direction.y, isInUnitDisk);
    return nearest.distance();
}

auto intersectCone(
    const Ray& ray
) -> float
{
    const auto fromApex = ray.origin - Vec3{0, 1, 0};
    Nearest nearest(ray);
    nearest.consider(coneRoots(fromApex, ray.direction), isInUnitHeight);
    nearest.consider(-ray.origin.y / ray.direction.y, isInUnitDisk);
    return nearest.distance();
}

auto intersectEndless(
    const Ray& ray, const Roots& roots
) -> float
{
    Nearest nearest(ray);
    nearest.consider(roots, [](const Vec3&) -> bool { return true; });
    return nearest.distance();
}

auto torusDistance(
    const Vec3& point, float tubeRadius
) -> float
{
    const auto ring = std::sqrt((point.x * point.x) + (point.y * point.y)) - 1;
    return std::sqrt((ring * ring) + (point.z * point.z)) - tubeRadius;
}

auto intersectTorus(
    const Ray& ray, float tubeRadius
) -> float
{
    constexpr auto mostSteps = 192;
    constexpr auto precision = 2e-5F;

    const auto speed = length(ray.direction);
    const Ray unit{.origin = ray.origin, .direction = ray.direction / speed};
    const auto reach = 1 + tubeRadius + 1e-3F;
    const auto b = dot(unit.origin, unit.direction);
    const auto discriminant = (b * b) - dot(unit.origin, unit.origin) + (reach * reach);

    if (discriminant < 0)
    {
        return infinity;
    }

    const auto exit = std::sqrt(discriminant) - b;
    auto distance = std::max(0.0F, -b - std::sqrt(discriminant));

    if (distance == 0 && std::abs(torusDistance(unit.origin, tubeRadius)) < 4 * precision)
    {
        distance = 8 * precision;
    }

    for (auto step = 0; step < mostSteps && distance < exit; ++step)
    {
        const auto gap = std::abs(torusDistance(unit.at(distance), tubeRadius));

        if (gap < precision)
        {
            return distance / speed;
        }

        distance += gap;
    }

    return infinity;
}

auto aroundY(
    const Vec3& point
) -> float
{
    return (std::atan2(-point.z, point.x) + pi) / (2 * pi);
}

auto levelsOf(
    const Shape& shape
) -> int
{
    return static_cast<int>(shape.parameter);
}

auto fraction(
    float value
) -> float
{
    return value - std::floor(value);
}

} // namespace

auto intersectShape(
    const Shape& shape, const Ray& ray, float farthest
) -> float
{
    if (shape.isRound())
    {
        const auto distance = intersectSphere(
            {.origin = (ray.origin - shape.roundCenter) / shape.roundRadius,
             .direction = ray.direction / shape.roundRadius}
        );
        return distance < farthest ? distance : infinity;
    }

    const Ray local{
        .origin = shape.toObject.point(ray.origin),
        .direction = shape.toObject.vector(ray.direction),
    };

    const auto distance = [&] -> float {
        switch (shape.kind)
        {
        case ShapeKind::Sphere:
            return intersectSphere(local);

        case ShapeKind::Cylinder:
            return intersectCylinder(local);

        case ShapeKind::Cone:
            return intersectCone(local);

        case ShapeKind::Torus:
            return intersectTorus(local, shape.parameter);

        case ShapeKind::InfiniteCylinder:
            return intersectEndless(local, cylinderRoots(local));

        case ShapeKind::InfiniteCone:
            return intersectEndless(local, coneRoots(local.origin, local.direction));

        case ShapeKind::Menger:
            return MengerSponge(levelsOf(shape)).intersect(local);

        case ShapeKind::Sierpinski:
            return SierpinskiPyramid(levelsOf(shape)).intersect(local);

        case ShapeKind::Tanglecube:
            return tanglecube::intersect(local);

        case ShapeKind::Moebius:
            return moebius::intersect(local, shape.parameter);
        }

        return infinity;
    }();

    return distance < farthest ? distance : infinity;
}

auto intersectFacet(
    const Facet& facet, const Ray& ray
) -> bool
{
    const auto p = cross(ray.direction, facet.edge2);
    const auto scale = 1 / dot(facet.edge1, p);
    const auto s = ray.origin - facet.origin;
    const auto u = dot(s, p) * scale;
    const auto q = cross(s, facet.edge1);
    const auto v = dot(ray.direction, q) * scale;
    const auto limit = facet.kind == FacetKind::Quad ? std::max(u, v) : u + v;

    return u >= 0 && v >= 0 && limit <= 1 && dot(facet.edge2, q) * scale > 0;
}

auto contains(
    const Shape& shape, const Vec3& point
) -> bool
{
    const auto local = shape.toObject.point(point);
    const auto radiusSquared = (local.x * local.x) + (local.z * local.z);

    switch (shape.kind)
    {
    case ShapeKind::Sphere:
        return dot(local, local) < 1;

    case ShapeKind::Cylinder:
        return isInUnitHeight(local) && radiusSquared < 1;

    case ShapeKind::Cone:
        return isInUnitHeight(local) && radiusSquared < (1 - local.y) * (1 - local.y);

    case ShapeKind::Torus:
        return torusDistance(local, shape.parameter) < 0;

    case ShapeKind::InfiniteCylinder:
        return radiusSquared < 1;

    case ShapeKind::InfiniteCone:
        return radiusSquared < local.y * local.y;

    case ShapeKind::Menger:
        return MengerSponge(levelsOf(shape)).contains(local);

    case ShapeKind::Sierpinski:
        return SierpinskiPyramid(levelsOf(shape)).contains(local);

    case ShapeKind::Tanglecube:
        return tanglecube::contains(local);

    case ShapeKind::Moebius:
        return false;
    }

    return false;
}

auto shapePointAt(
    const Shape& shape, const Vec3& worldPosition, bool needsUv
) -> ShapePoint
{
    if (shape.isRound() && !needsUv)
    {
        const auto outward = normalize(worldPosition - shape.roundCenter);
        return {.position = shape.roundCenter + (outward * shape.roundRadius), .normal = outward};
    }

    auto local = shape.toObject.point(worldPosition);
    const auto radius = std::sqrt((local.x * local.x) + (local.z * local.z));
    Vec3 normal;
    Vec3 tangent{local.z, 0, -local.x};
    Vec2 uv{.x = needsUv && shape.kind != ShapeKind::Torus ? aroundY(local) : 0, .y = 0};

    const auto capNormal = [&](float direction) -> void {
        normal = {0, direction, 0};
        tangent = {1, 0, 0};
        uv = {.x = (local.x + 1) / 2, .y = (1 - (direction * local.z)) / 2};
    };

    const auto use = [&](const ShapeSurface& surface) -> void {
        local = surface.point;
        normal = surface.normal;
        tangent = surface.tangent;
        uv = surface.uv;
    };

    switch (shape.kind)
    {
    case ShapeKind::Sphere:
        local = normalize(local);
        normal = local;
        uv.y = needsUv ? std::acos(std::clamp(-local.y, -1.0F, 1.0F)) / pi : 0;
        break;

    case ShapeKind::Cylinder: {
        const auto toSide = std::abs(radius - 1);

        if (std::min(std::abs(local.y), std::abs(local.y - 1)) < toSide)
        {
            capNormal(local.y < 0.5F ? -1.0F : 1.0F);
            break;
        }

        normal = {local.x, 0, local.z};
        uv.y = local.y;
        break;
    }

    case ShapeKind::Cone:
        if (std::abs(local.y) < std::abs(radius - (1 - local.y)))
        {
            capNormal(-1);
            break;
        }

        normal = {local.x, radius, local.z};
        uv.y = local.y;
        break;

    case ShapeKind::Torus: {
        const auto toAxis = std::sqrt((local.x * local.x) + (local.y * local.y));
        const Vec3 ring{local.x / toAxis, local.y / toAxis, 0};
        normal = local - ring;
        tangent = {-local.y, local.x, 0};

        if (needsUv)
        {
            uv = {
                .x = (std::atan2(local.y, local.x) + pi) / (2 * pi),
                .y = (std::atan2(local.z, toAxis - 1) + pi) / (2 * pi),
            };
        }

        break;
    }

    case ShapeKind::InfiniteCylinder:
        normal = {local.x, 0, local.z};
        uv.y = fraction(local.y);
        break;

    case ShapeKind::InfiniteCone:
        normal = {local.x, -local.y, local.z};
        uv.y = fraction(local.y);
        break;

    case ShapeKind::Menger:
        use(MengerSponge(levelsOf(shape)).surfaceAt(local));
        break;

    case ShapeKind::Sierpinski:
        use(SierpinskiPyramid(levelsOf(shape)).surfaceAt(local));
        break;

    case ShapeKind::Tanglecube:
        use(tanglecube::surfaceAt(local));
        break;

    case ShapeKind::Moebius:
        use(moebius::surfaceAt(local, shape.parameter));
        break;
    }

    if (dot(tangent, tangent) == 0)
    {
        tangent = {1, 0, 0};
    }

    if (dot(normal, normal) == 0)
    {
        normal = {0, 1, 0};
    }

    return {
        .position = shape.toWorld.point(local),
        .normal = normalize(shape.toObject.transposedVector(normal)),
        .tangent = normalize(shape.toWorld.vector(tangent)),
        .uv = uv,
    };
}

} // namespace raytracer
