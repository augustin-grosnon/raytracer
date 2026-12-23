#ifndef RAYTRACER_SCENE_SCENEOBJECT_HPP
#define RAYTRACER_SCENE_SCENEOBJECT_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace raytracer
{

struct Placement
{
    Vec3 move;
    float turn = 0;
    float size = 1;
};

// * an object of the file, which can be a whole mesh. Its primitives follow each other in the
// scene.
struct SceneObject
{
    std::string name;
    Vec3 center;
    std::uint32_t first = 0;
    std::uint32_t count = 1;
    bool isShape = false;
    bool isPlaced = false;
    Placement placement;
};

struct Geometry
{
    std::vector<Facet> facets;
    std::vector<FacetAttributes> facetAttributes;
    std::vector<Shape> shapes;

    [[nodiscard]] static auto of(const Scene& scene) -> Geometry;
};

auto placeObject(Scene& scene, const Geometry& original, const SceneObject& object) -> void;

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENEOBJECT_HPP
