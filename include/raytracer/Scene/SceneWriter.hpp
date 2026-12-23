#ifndef RAYTRACER_SCENE_SCENEWRITER_HPP
#define RAYTRACER_SCENE_SCENEWRITER_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneSource.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace raytracer
{

// * writes a scene that includes another one, and replaces its image, its camera, its environment
// * and some of its materials.
[[nodiscard]] auto sceneText(
    const std::filesystem::path& base,
    const std::filesystem::path& folder,
    const Scene& scene,
    const SceneSource& source,
    std::span<const std::uint32_t> changedMaterials
) -> std::string;

[[nodiscard]] auto saveText(const std::filesystem::path& file, const std::string& text)
    -> Result<void>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENEWRITER_HPP
