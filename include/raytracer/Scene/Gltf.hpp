#ifndef RAYTRACER_SCENE_GLTF_HPP
#define RAYTRACER_SCENE_GLTF_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Scene/Mesh.hpp"

#include <filesystem>

namespace raytracer
{

[[nodiscard]] auto isGltf(const std::filesystem::path& path) -> bool;

// * the triangles of the default scene, with their materials.
[[nodiscard]] auto loadGltf(const std::filesystem::path& path) -> Result<Mesh>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_GLTF_HPP
