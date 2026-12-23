#ifndef RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP
#define RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP

#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/MaterialReader.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Mesh.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <optional>
#include <string>

namespace raytracer
{

class ObjectReader
{
public:

    ObjectReader(
        Scene& scene, Geometry& geometry, const FileResolver& files, MaterialReader& materials
    );

    auto read(const Setting& object) -> void;

private:

    auto addFacets(const Setting& object, const Mesh& mesh, std::optional<Vec3> center = {})
        -> void;

    auto
    addShape(const Setting& object, ShapeKind kind, const Transform& toPlace, float parameter = 0)
        -> void;

    auto addCopy(const Setting& original) -> void;

    Scene& scene_;
    Geometry& geometry_;
    const FileResolver& files_;
    MaterialReader& materials_;
    std::string name_;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP
