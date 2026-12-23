#ifndef RAYTRACER_SCENE_SCENEOBJECT_HPP
#define RAYTRACER_SCENE_SCENEOBJECT_HPP

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace raytracer
{

struct Scene;

struct Placement
{
    Vec3 move;
    float turn = 0;
    float size = 1;
};

// * an object of the file, which can be a whole mesh. Its primitives follow each other, from
// * `source` in Geometry and from `first` in the scene.
struct SceneObject
{
    std::string name;
    Vec3 center;
    std::uint32_t source = 0;
    std::uint32_t first = 0;
    std::uint32_t count = 1;
    bool isShape = false;
    bool isPlaced = false;
    bool isRemoved = false;
    Placement placement;

    // * the text that adds it to a file, empty when the file already has it.
    std::string definition;
};

// * the primitives as the files describe them, before any placement.
struct Geometry
{
    std::vector<Facet> facets;
    std::vector<FacetAttributes> facetAttributes;
    std::vector<Shape> shapes;

    [[nodiscard]] auto boundsOf(const SceneObject& object) const -> Bounds;

    [[nodiscard]] auto materialOf(const SceneObject& object) const -> std::uint32_t;
};

auto placeObject(Scene& scene, const Geometry& original, const SceneObject& object) -> void;

// * fills the scene again with the objects that are not removed.
auto arrangeObjects(Scene& scene, const Geometry& original) -> void;

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENEOBJECT_HPP
