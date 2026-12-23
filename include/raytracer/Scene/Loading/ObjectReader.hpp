#ifndef RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP
#define RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/MaterialReader.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Mesh.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Shape.hpp"

#include <optional>
#include <string>

namespace raytracer
{

class ObjectReader
{
public:

    ObjectReader(
        Scene& scene, SceneSource& source, const FileResolver& files, MaterialReader& materials
    );

    auto read(const Setting& object) -> void;

private:

    auto addFacets(const Setting& object, const Mesh& mesh, std::optional<Vec3> center = {})
        -> void;

    auto addShape(const Setting& object, ShapeKind kind, const Vec3& scale, float tubeRadius = 0)
        -> void;

    Scene& scene_;
    SceneSource& source_;
    const FileResolver& files_;
    MaterialReader& materials_;
    std::string name_;
    int count_ = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LOADING_OBJECTREADER_HPP
