#ifndef RAYTRACER_SCENE_LOADING_MATERIALREADER_HPP
#define RAYTRACER_SCENE_LOADING_MATERIALREADER_HPP

#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Mesh.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>

namespace raytracer
{

struct Appearance
{
    std::uint32_t material = 0;
    std::int32_t medium = none;
};

class MaterialReader
{
public:

    MaterialReader(Scene& scene, SceneSource& source, const FileResolver& files);

    auto addNamed(const Setting& materials) -> void;

    [[nodiscard]] auto readAppearance(const Setting& object, const std::string& objectName)
        -> Appearance;

    // * adds a material that comes with the mesh of an object, unless the scene replaces it.
    [[nodiscard]] auto
    addMeshMaterial(const Setting& object, const MeshMaterial& source, const std::string& name)
        -> std::uint32_t;

private:

    [[nodiscard]] auto addImage(const Setting& setting, const std::filesystem::path& path)
        -> std::uint32_t;

    [[nodiscard]] auto readTexture(const Setting& setting) -> std::uint32_t;

    [[nodiscard]] auto readColor(const Setting& group) -> std::uint32_t;

    [[nodiscard]] auto readMaterial(const Setting& group, const std::string& name) -> std::uint32_t;

    [[nodiscard]] auto addTexture(const Texture& texture) -> std::uint32_t;

    [[nodiscard]] auto addMaterial(const Material& material, const std::string& name)
        -> std::uint32_t;

    Scene& scene_;
    SceneSource& source_;
    const FileResolver& files_;
    std::map<std::string, std::uint32_t, std::less<>> materials_;
    std::map<std::filesystem::path, std::uint32_t> imagesByPath_;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LOADING_MATERIALREADER_HPP
