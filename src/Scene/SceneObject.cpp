#include "raytracer/Scene/SceneObject.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace raytracer
{

auto Geometry::boundsOf(
    const SceneObject& object
) const -> Bounds
{
    if (object.isShape)
    {
        return shapes[object.source].bounds();
    }

    Bounds bounds;

    for (const auto& facet : std::span(facets).subspan(object.source, object.count))
    {
        bounds.grow(facet.bounds());
    }

    return bounds;
}

auto Geometry::materialOf(
    const SceneObject& object
) const -> std::uint32_t
{
    return object.isShape ? shapes[object.source].material
                          : facetAttributes[object.source].material;
}

auto placeObject(
    Scene& scene, const Geometry& original, const SceneObject& object
) -> void
{
    const auto& [move, turn, size] = object.placement;
    const auto transform = Transform::translate(object.center + move) *
                           Transform::rotate({0, 1, 0}, turn) * Transform::scale(Vec3{size}) *
                           Transform::translate(-object.center);
    const auto toObject = transform.inverse();

    if (object.isShape)
    {
        auto& shape = scene.shapes[object.first];
        shape.toWorld = transform * original.shapes[object.source].toWorld;
        shape.toObject = shape.toWorld.inverse();
        return;
    }

    for (auto index = std::size_t{0}; index < object.count; ++index)
    {
        const auto& from = original.facets[object.source + index];
        auto& facet = scene.facets[object.first + index];
        facet.origin = transform.point(from.origin);
        facet.edge1 = transform.vector(from.edge1);
        facet.edge2 = transform.vector(from.edge2);

        std::ranges::transform(
            original.facetAttributes[object.source + index].normals,
            scene.facetAttributes[object.first + index].normals.begin(),
            [&](const Vec3& normal) -> Vec3 { return toObject.transposedVector(normal); }
        );
    }
}

auto arrangeObjects(
    Scene& scene, const Geometry& original
) -> void
{
    scene.facets.clear();
    scene.facetAttributes.clear();
    scene.shapes.clear();

    for (auto& object : scene.objects)
    {
        if (object.isRemoved)
        {
            continue;
        }

        if (object.isShape)
        {
            object.first = static_cast<std::uint32_t>(scene.shapes.size());
            scene.shapes.push_back(original.shapes[object.source]);
        }
        else
        {
            object.first = static_cast<std::uint32_t>(scene.facets.size());
            scene.facets.append_range(
                std::span(original.facets).subspan(object.source, object.count)
            );
            scene.facetAttributes.append_range(
                std::span(original.facetAttributes).subspan(object.source, object.count)
            );
        }

        if (object.isPlaced)
        {
            placeObject(scene, original, object);
        }
    }
}

} // namespace raytracer
