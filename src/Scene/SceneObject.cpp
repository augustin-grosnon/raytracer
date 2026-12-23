#include "raytracer/Scene/SceneObject.hpp"

#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <cstddef>

namespace raytracer
{

auto Geometry::of(
    const Scene& scene
) -> Geometry
{
    return {
        .facets = scene.facets,
        .facetAttributes = scene.facetAttributes,
        .shapes = scene.shapes,
    };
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
        shape.toWorld = transform * original.shapes[object.first].toWorld;
        shape.toObject = shape.toWorld.inverse();
        return;
    }

    for (auto index = std::size_t{object.first}; index < object.first + object.count; ++index)
    {
        const auto& facet = original.facets[index];
        scene.facets[index].origin = transform.point(facet.origin);
        scene.facets[index].edge1 = transform.vector(facet.edge1);
        scene.facets[index].edge2 = transform.vector(facet.edge2);

        std::ranges::transform(
            original.facetAttributes[index].normals,
            scene.facetAttributes[index].normals.begin(),
            [&](const Vec3& normal) -> Vec3 { return toObject.transposedVector(normal); }
        );
    }
}

} // namespace raytracer
