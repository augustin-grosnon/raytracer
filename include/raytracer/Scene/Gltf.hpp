#ifndef RAYTRACER_SCENE_GLTF_HPP
#define RAYTRACER_SCENE_GLTF_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Scene/Mesh.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>

namespace raytracer
{

[[nodiscard]] auto isGltf(const std::filesystem::path& path) -> bool;

// * an image inside a glTF file, written `model.glb#0`.
struct GltfImage
{
    std::filesystem::path file;
    std::size_t index = 0;
};

[[nodiscard]] auto gltfImageAt(const std::filesystem::path& path) -> std::optional<GltfImage>;

[[nodiscard]] auto loadGltfImage(const GltfImage& source) -> Result<Image<Rgba8>>;

[[nodiscard]] auto loadGltf(const std::filesystem::path& path) -> Result<Mesh>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_GLTF_HPP
