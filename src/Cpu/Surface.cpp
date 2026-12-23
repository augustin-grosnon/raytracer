#include "raytracer/Cpu/Surface.hpp"

#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Basis.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/ShapeIntersection.hpp"

#include <algorithm>
#include <cstdint>

namespace raytracer
{

namespace
{

constexpr auto offsetScale = 1e-5F;
constexpr auto smallestOffset = 1e-5F;

struct Frame
{
    Vec3 normal;
    Vec3 tangent;
};

auto tangentOf(
    const Facet& facet, const FacetAttributes& attributes
) -> Vec3
{
    const auto& [a, b, c] = attributes.uvs;
    const Vec2 along1{.x = b.x - a.x, .y = b.y - a.y};
    const Vec2 along2{.x = c.x - a.x, .y = c.y - a.y};
    const auto determinant = (along1.x * along2.y) - (along2.x * along1.y);

    return determinant == 0 ? facet.edge1
                            : ((facet.edge1 * along2.y) - (facet.edge2 * along1.y)) / determinant;
}

auto facingBasis(
    const Frame& frame, const Vec3& outward, bool isFront
) -> Basis
{
    const auto normal = isFront ? frame.normal : -frame.normal;
    const auto along = frame.tangent - (frame.normal * dot(frame.normal, frame.tangent));

    if (dot(along, along) < 1e-12F)
    {
        return Basis::around(isFront ? outward : -outward);
    }

    const auto tangent = normalize(along);
    return {.tangent = tangent, .bitangent = cross(frame.normal, tangent), .normal = normal};
}

} // namespace

auto offsetPoint(
    const Vec3& point, const Vec3& outward, const Vec3& direction, float reach
) -> Vec3
{
    const auto distance = std::max(smallestOffset, offsetScale * reach);
    return point + (outward * (dot(direction, outward) < 0 ? -distance : distance));
}

auto Surface::at(
    const Scene& scene, const Ray& ray, const Hit& hit
) -> Surface
{
    Surface result;
    Frame frame;

    if (hit.isShape)
    {
        const auto& shape = scene.shapes[hit.primitive];
        const auto located = shapePointAt(shape, ray.at(hit.distance), !scene.images.empty());
        const auto extent = std::max(
            {largestMagnitude(shape.toWorld.x),
             largestMagnitude(shape.toWorld.y),
             largestMagnitude(shape.toWorld.z)}
        );

        result.point = located.position;
        result.outward = located.normal;
        result.uv = located.uv;
        result.material = shape.material;
        result.medium = shape.medium;
        result.light = shape.light;
        result.reach = std::max(largestMagnitude(located.position), extent);
        frame = {.normal = located.normal, .tangent = located.tangent};
    }
    else
    {
        const auto& facet = scene.facets[hit.primitive];
        const auto& attributes = scene.facetAttributes[hit.primitive];
        const auto [u, v] = hit.position;
        const auto& [uvA, uvB, uvC] = attributes.uvs;
        const auto& [normalA, normalB, normalC] = attributes.normals;

        result.point = facet.origin + (facet.edge1 * u) + (facet.edge2 * v);
        result.outward = normalize(cross(facet.edge1, facet.edge2));
        result.uv = {
            .x = uvA.x + (u * (uvB.x - uvA.x)) + (v * (uvC.x - uvA.x)),
            .y = uvA.y + (u * (uvB.y - uvA.y)) + (v * (uvC.y - uvA.y)),
        };
        result.material = attributes.material;
        result.medium = attributes.medium;
        result.light = attributes.light;
        result.reach = largestMagnitude(result.point);

        const auto smooth = normalA + ((normalB - normalA) * u) + ((normalC - normalA) * v);
        frame = {
            .normal = dot(smooth, smooth) > 0 ? normalize(smooth) : result.outward,
            .tangent = scene.images.empty() ? Vec3{} : tangentOf(facet, attributes),
        };
    }

    result.isFront = dot(ray.direction, result.outward) < 0;

    if (const auto map = scene.materials[result.material].normalMap; map == none)
    {
        result.shading = Basis::around(result.isFront ? frame.normal : -frame.normal);
    }
    else
    {
        result.shading = facingBasis(frame, result.outward, result.isFront);
        const auto local = mappedNormal(scene, static_cast<std::uint32_t>(map), result.uv);
        result.shading = Basis::around(normalize(result.shading.toWorld(local)));
    }

    if (dot(result.shading.normal, ray.direction) >= 0)
    {
        result.shading = Basis::around(result.isFront ? result.outward : -result.outward);
    }

    if (const auto& material = scene.materials[result.material]; material.brushed > 0)
    {
        const Frame strokes{.normal = result.shading.normal, .tangent = material.strokes};
        result.shading = facingBasis(strokes, result.shading.normal, true);
    }

    return result;
}

auto Surface::leave(
    const Vec3& direction
) const -> Ray
{
    return {.origin = offsetPoint(point, outward, direction, reach), .direction = direction};
}

auto Surface::texturePoint() const -> Vec3
{
    return offsetPoint(point, outward, -outward, reach * 10);
}

} // namespace raytracer
