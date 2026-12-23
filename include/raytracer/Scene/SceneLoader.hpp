#ifndef RAYTRACER_SCENE_SCENELOADER_HPP
#define RAYTRACER_SCENE_SCENELOADER_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneSource.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace raytracer
{

struct LoadedScene
{
    Scene scene;
    SceneSource source;
    std::vector<std::filesystem::path> files;
};

[[nodiscard]] auto loadScene(const std::filesystem::path& path) -> Result<LoadedScene>;

// * adds an object written like in the `objects` list of a file.
[[nodiscard]] auto addObject(Scene& scene, SceneSource& source, const std::string& definition)
    -> Result<void>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENELOADER_HPP
