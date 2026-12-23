#ifndef RAYTRACER_SCENE_SCENESOURCE_HPP
#define RAYTRACER_SCENE_SCENESOURCE_HPP

#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/Sky.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace raytracer
{

struct SceneSource
{
    // * in the order of Scene::materials.
    std::vector<std::string> materialNames;

    // * in the order of Scene::images.
    std::vector<std::filesystem::path> imagePaths;
    std::filesystem::path environmentImage;
    std::optional<Sky> sky;
    Geometry original;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENESOURCE_HPP
