#ifndef RAYTRACER_SCENE_SCENESOURCE_HPP
#define RAYTRACER_SCENE_SCENESOURCE_HPP

#include "raytracer/Scene/Sky.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace raytracer
{

// * what a scene was read from, to show it and to write it back.
struct SceneSource
{
    // * in the order of Scene::materials. A material written in an object is named after the
    // * type and the place of the object, like sphere-3.
    std::vector<std::string> materialNames;

    // * in the order of Scene::images.
    std::vector<std::filesystem::path> imagePaths;
    std::filesystem::path environmentImage;
    std::optional<Sky> sky;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENESOURCE_HPP
