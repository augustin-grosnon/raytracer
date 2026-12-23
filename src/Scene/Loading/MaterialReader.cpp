#include "raytracer/Scene/Loading/MaterialReader.hpp"

#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Gltf.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"
#include "raytracer/Scene/Mesh.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace raytracer
{

namespace
{

struct Preset
{
    Material material;
    Vec3 color;
};

} // namespace

MaterialReader::MaterialReader(
    Scene& scene, SceneSource& source, const FileResolver& files
)
    : scene_(scene)
    , source_(source)
    , files_(files)
{
}

auto MaterialReader::addNamed(
    const Setting& materials
) -> void
{
    if (!materials.isGroup())
    {
        throw SceneError(materials, "expected a group between braces");
    }

    for (const auto& material : materials)
    {
        materials_.insert_or_assign(material.getName(), readMaterial(material, material.getName()));
    }
}

auto MaterialReader::readAppearance(
    const Setting& object, const std::string& objectName
) -> Appearance
{
    Appearance result;

    if (object.exists("medium"))
    {
        const auto& group = object["medium"];
        auto& media = scene_.media;
        expectKeys(group, {"density", "absorption", "forward", "color", "texture"});

        if (media.size() == Scene::mostMedia)
        {
            throw SceneError(
                group, std::format("a scene can have {} media at most", Scene::mostMedia)
            );
        }

        Medium medium{.texture = readColor(group)};
        readOptional(group, "absorption", medium.absorption, toVector);
        readOptional(group, "forward", medium.forward, toFloat);

        if (!group.exists("absorption") || group.exists("density"))
        {
            medium.density = toPositive(required(group, "density"));
        }

        if (std::abs(medium.forward) >= 1)
        {
            throw SceneError(group["forward"], "expected a number between -1 and 1");
        }

        media.push_back(medium);
        result.medium = static_cast<std::int32_t>(media.size() - 1);
    }

    if (!object.exists("material") && object.exists("medium"))
    {
        result.material = addMaterial({.kind = MaterialKind::Boundary}, objectName);
        return result;
    }

    const auto& setting = required(object, "material");

    if (setting.isGroup())
    {
        const auto replaced = materials_.find(objectName);
        result.material =
            replaced != materials_.end() ? replaced->second : readMaterial(setting, objectName);
        return result;
    }

    const auto name = toText(setting);
    const auto known = materials_.find(name);

    if (known == materials_.end())
    {
        throw SceneError(setting, std::format("unknown material \"{}\"", name));
    }

    result.material = known->second;
    return result;
}

auto MaterialReader::addMeshMaterial(
    const Setting& object, const MeshMaterial& source, const std::string& name
) -> std::uint32_t
{
    if (const auto replaced = materials_.find(name); replaced != materials_.end())
    {
        return replaced->second;
    }

    Texture texture{.color = source.color};
    auto material = source.material;

    if (!source.image.empty())
    {
        texture.kind = TextureKind::Image;
        texture.image = addImage(object, source.image);
    }

    if (!source.normalMap.empty())
    {
        material.normalMap = static_cast<std::int32_t>(addImage(object, source.normalMap));
    }

    material.texture = addTexture(texture);
    return addMaterial(material, name);
}

auto MaterialReader::addImage(
    const Setting& setting, const std::filesystem::path& path
) -> std::uint32_t
{
    if (const auto known = imagesByPath_.find(path); known != imagesByPath_.end())
    {
        return known->second;
    }

    const auto inside = gltfImageAt(path);
    auto& images = scene_.images;
    images.push_back(unwrap(setting, inside ? loadGltfImage(*inside) : loadImage(path)));
    source_.imagePaths.push_back(path);

    const auto index = static_cast<std::uint32_t>(images.size() - 1);
    imagesByPath_.emplace(path, index);
    return index;
}

// NOLINTNEXTLINE(misc-no-recursion)
auto MaterialReader::readTexture(
    const Setting& setting
) -> std::uint32_t
{
    static constexpr std::array kinds{
        std::pair{std::string_view("checker"), TextureKind::Checker},
        std::pair{std::string_view("noise"), TextureKind::Noise},
        std::pair{std::string_view("turbulence"), TextureKind::Turbulence},
        std::pair{std::string_view("marble"), TextureKind::Marble},
        std::pair{std::string_view("image"), TextureKind::Image},
    };

    if (!setting.isGroup())
    {
        return addTexture({.color = toVector(setting)});
    }

    Texture texture{.kind = choose(required(setting, "type"), kinds)};

    if (texture.kind == TextureKind::Image)
    {
        expectKeys(setting, {"type", "path", "color"});
        texture.image = addImage(setting["path"], files_.resolve(required(setting, "path")));
    }
    else if (texture.kind == TextureKind::Checker)
    {
        expectKeys(setting, {"type", "size", "even", "odd"});
        texture.frequency = 1 / toPositive(required(setting, "size"));
        texture.even = readTexture(required(setting, "even"));
        texture.odd = readTexture(required(setting, "odd"));
    }
    else
    {
        expectKeys(setting, {"type", "frequency", "color"});
        readOptional(setting, "frequency", texture.frequency, toFloat);
    }

    readOptional(setting, "color", texture.color, toVector);
    return addTexture(texture);
}

auto MaterialReader::readColor(
    const Setting& group, const Vec3& usual
) -> std::uint32_t
{
    if (group.exists("texture"))
    {
        return readTexture(group["texture"]);
    }

    return group.exists("color") ? readTexture(group["color"]) : addTexture({.color = usual});
}

auto MaterialReader::readMaterial(
    const Setting& group, const std::string& name
) -> std::uint32_t
{
    static constexpr auto named = [](std::string_view type,
                                     const Material& material,
                                     const Vec3& color =
                                         Vec3{1}) -> std::pair<std::string_view, Preset> {
        return std::pair{type, Preset{.material = material, .color = color}};
    };
    static constexpr std::array presets{
        named("diffuse", {.kind = MaterialKind::Diffuse}),
        named("metal", {.kind = MaterialKind::Metal}),
        named("gold", {.kind = MaterialKind::Metal}, {1, 0.78F, 0.34F}),
        named("silver", {.kind = MaterialKind::Metal}, {0.97F, 0.96F, 0.92F}),
        named("copper", {.kind = MaterialKind::Metal}, {0.96F, 0.64F, 0.54F}),
        named("aluminium", {.kind = MaterialKind::Metal}, {0.91F, 0.92F, 0.92F}),
        named("iron", {.kind = MaterialKind::Metal}, {0.56F, 0.57F, 0.58F}),
        named("glass", {.kind = MaterialKind::Glass}),
        named(
            "liquid",
            {.kind = MaterialKind::Glass, .refractiveIndex = 1.33F, .clearDistance = 1},
            {0.7F, 0.95F, 0.99F}
        ),
        named(
            "wax",
            {.kind = MaterialKind::Glass,
             .roughness = 0.5F,
             .refractiveIndex = 1.45F,
             .clearDistance = 1,
             .cloudiness = 10},
            {0.95F, 0.85F, 0.6F}
        ),
        named("plastic", {.kind = MaterialKind::Plastic}),
        named("velvet", {.kind = MaterialKind::Velvet, .roughness = 0.3F}),
        named("paper", {.kind = MaterialKind::Paper}),
        named("light", {.kind = MaterialKind::Light}),
    };

    expectKeys(
        group,
        {"type",
         "color",
         "texture",
         "roughness",
         "refractiveIndex",
         "dispersion",
         "thin",
         "film",
         "intensity",
         "normalMap",
         "brushed",
         "strokes",
         "through",
         "distance",
         "cloudiness"}
    );

    auto [material, color] = choose(required(group, "type"), presets);

    if (isLiquid(material) && group.exists("texture"))
    {
        throw SceneError(group["texture"], "a liquid has one color, set with \"color\"");
    }

    material.texture = readColor(group, color);
    readOptional(group, "roughness", material.roughness, toFloat);
    readOptional(group, "refractiveIndex", material.refractiveIndex, toPositive);
    readOptional(group, "dispersion", material.dispersion, toFloat);
    readOptional(group, "intensity", material.intensity, toFloat);
    readOptional(group, "brushed", material.brushed, toFloat);
    readOptional(group, "strokes", material.strokes, toVector);
    readOptional(group, "through", material.through, toFloat);
    readOptional(group, "cloudiness", material.cloudiness, toFloat);

    if (group.exists("distance"))
    {
        if (!isLiquid(material))
        {
            throw SceneError(group["distance"], "only a liquid or wax has a distance");
        }

        material.clearDistance = toPositive(group["distance"]);
    }

    if (group.exists("thin"))
    {
        material.isThin = toFlag(group["thin"]) ? 1 : 0;
    }

    if (group.exists("film"))
    {
        const auto& film = group["film"];
        expectKeys(film, {"thickness", "refractiveIndex"});
        material.filmThickness = toPositive(required(film, "thickness"));
        readOptional(film, "refractiveIndex", material.filmIndex, toPositive);
    }

    if (group.exists("normalMap"))
    {
        material.normalMap = static_cast<std::int32_t>(
            addImage(group["normalMap"], files_.resolve(group["normalMap"]))
        );
    }

    return addMaterial(material, name);
}

auto MaterialReader::addTexture(
    const Texture& texture
) -> std::uint32_t
{
    scene_.textures.push_back(texture);
    return static_cast<std::uint32_t>(scene_.textures.size() - 1);
}

auto MaterialReader::addMaterial(
    const Material& material, const std::string& name
) -> std::uint32_t
{
    source_.materialNames.push_back(name);
    scene_.materials.push_back(material);
    return static_cast<std::uint32_t>(scene_.materials.size() - 1);
}

} // namespace raytracer
