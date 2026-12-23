#include "raytracer/Scene/SceneWriter.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <span>
#include <string>
#include <string_view>

namespace raytracer
{

namespace
{

// ! libconfig refuses a vector that mixes 1 and 0.5, so every number has a decimal point.
auto toText(
    float value
) -> std::string
{
    auto text = std::format("{:.6g}", value);

    if (text.find_first_of(".e") == std::string::npos)
    {
        text += ".0";
    }

    return text;
}

auto toText(
    const Vec3& value
) -> std::string
{
    return std::format("[{}, {}, {}]", toText(value.x), toText(value.y), toText(value.z));
}

class Writer
{
public:

    Writer(
        const std::filesystem::path& folder, const Scene& scene, const SceneSource& source
    )
        : folder_(folder)
        , scene_(scene)
        , source_(source)
    {
    }

    [[nodiscard]] auto pathOf(
        const std::filesystem::path& file
    ) const -> std::string
    {
        return std::format("\"{}\"", std::filesystem::proximate(file, folder_).generic_string());
    }

    [[nodiscard]] auto image() const -> std::string
    {
        const auto& settings = scene_.settings;

        return std::format(
            "image = {{\n    width = {};\n    height = {};\n    samples = {};\n    depth = {};\n"
            "    noiseThreshold = {};\n    denoise = {};\n    exposure = {};\n"
            "    toneMapping = \"{}\";\n}};\n",
            settings.size.width,
            settings.size.height,
            settings.samples,
            settings.depth,
            toText(settings.noiseThreshold),
            settings.denoise,
            toText(settings.display.exposure),
            settings.display.toneMapping == Display::ToneMapping::Aces ? "aces" : "clip"
        );
    }

    [[nodiscard]] auto camera() const -> std::string
    {
        const auto& camera = scene_.camera;
        auto text = std::format(
            "camera = {{\n    position = {};\n    target = {};\n    up = {};\n"
            "    fieldOfView = {};\n    aperture = {};\n",
            toText(camera.position),
            toText(camera.target),
            toText(camera.up),
            toText(camera.fieldOfView),
            toText(camera.aperture)
        );

        if (camera.focusDistance > 0)
        {
            text += std::format("    focusDistance = {};\n", toText(camera.focusDistance));
        }

        if (camera.blades > 0)
        {
            text += std::format("    blades = {};\n", camera.blades);
        }

        return text + std::format("    cut = {};\n}};\n", toText(camera.cut));
    }

    [[nodiscard]] auto environment() const -> std::string
    {
        const auto& environment = scene_.environment;
        auto text = std::format("environment = {{\n    color = {};\n", toText(environment.color));

        if (source_.sky)
        {
            text += std::format(
                "    sky = {{ sunHeight = {}; sunSize = {}; haze = {}; }};\n",
                toText(source_.sky->sunHeight),
                toText(source_.sky->sunSize),
                toText(source_.sky->haze)
            );
        }
        else if (environment.image)
        {
            text += std::format("    image = {};\n", pathOf(source_.environmentImage));
        }

        return text + std::format("    rotation = {};\n}};\n", toText(environment.rotation));
    }

    [[nodiscard]] auto material(
        std::uint32_t index
    ) const -> std::string
    {
        const auto& material = scene_.materials[index];
        const auto hasIndex =
            material.kind == MaterialKind::Glass || material.kind == MaterialKind::Plastic;
        auto text = std::format(
            "    {} = {{ type = \"{}\"; {} = {};",
            source_.materialNames[index],
            isLiquid(material) ? "liquid" : nameOf(material.kind),
            isLiquid(material) ? "color" : "texture",
            isLiquid(material) ? toText(scene_.textures[material.texture].color)
                               : texture(material.texture)
        );

        const auto add = [&](std::string_view key, const std::string& value) -> void {
            text += std::format(" {} = {};", key, value);
        };

        if (material.kind == MaterialKind::Light)
        {
            add("intensity", toText(material.intensity));
        }
        else
        {
            add("roughness", toText(material.roughness));
        }

        if (hasIndex)
        {
            add("refractiveIndex", toText(material.refractiveIndex));
        }

        if (material.kind == MaterialKind::Glass)
        {
            add("dispersion", toText(material.dispersion));
            add("thin", material.isThin != 0 ? "true" : "false");
        }

        if (isLiquid(material))
        {
            add("distance", toText(material.clearDistance));
            add("cloudiness", toText(material.cloudiness));
        }

        if (material.kind == MaterialKind::Metal && material.brushed > 0)
        {
            add("brushed", toText(material.brushed));
            add("strokes", toText(material.strokes));
        }

        if (material.kind == MaterialKind::Paper)
        {
            add("through", toText(material.through));
        }

        if (material.filmThickness > 0)
        {
            add("film",
                std::format(
                    "{{ thickness = {}; refractiveIndex = {}; }}",
                    toText(material.filmThickness),
                    toText(material.filmIndex)
                ));
        }

        if (material.normalMap != none)
        {
            const auto image = static_cast<std::size_t>(material.normalMap);
            add("normalMap", pathOf(source_.imagePaths[image]));
        }

        return text + " };\n";
    }

private:

    [[nodiscard]] static auto nameOf(
        MaterialKind kind
    ) -> std::string_view
    {
        switch (kind)
        {
        case MaterialKind::Diffuse:
            return "diffuse";
        case MaterialKind::Metal:
            return "metal";
        case MaterialKind::Glass:
            return "glass";
        case MaterialKind::Plastic:
            return "plastic";
        case MaterialKind::Velvet:
            return "velvet";
        case MaterialKind::Paper:
            return "paper";
        case MaterialKind::Light:
            return "light";
        case MaterialKind::Boundary:
            break;
        }

        return {};
    }

    // NOLINTNEXTLINE(misc-no-recursion)
    [[nodiscard]] auto texture(
        std::uint32_t index
    ) const -> std::string
    {
        const auto& texture = scene_.textures[index];
        auto color = toText(texture.color);
        const auto withFrequency = [&](std::string_view type) -> std::string {
            return std::format(
                "{{ type = \"{}\"; frequency = {}; color = {}; }}",
                type,
                toText(texture.frequency),
                color
            );
        };

        switch (texture.kind)
        {
        case TextureKind::Solid:
            break;
        case TextureKind::Checker:
            return std::format(
                "{{ type = \"checker\"; size = {}; even = {}; odd = {}; }}",
                toText(1 / texture.frequency),
                this->texture(texture.even),
                this->texture(texture.odd)
            );
        case TextureKind::Noise:
            return withFrequency("noise");
        case TextureKind::Turbulence:
            return withFrequency("turbulence");
        case TextureKind::Marble:
            return withFrequency("marble");
        case TextureKind::Image:
            return std::format(
                "{{ type = \"image\"; path = {}; color = {}; }}",
                pathOf(source_.imagePaths[texture.image]),
                color
            );
        }

        return color;
    }

    const std::filesystem::path& folder_;
    const Scene& scene_;
    const SceneSource& source_;
};

auto objectsText(
    std::span<const SceneObject> objects
) -> std::string
{
    std::string text;

    for (const auto& object : objects)
    {
        if (!object.definition.empty())
        {
            text += std::format("{}    {}", text.empty() ? "" : ",\n", object.definition);
        }
    }

    return text.empty() ? text : std::format("\nobjects = (\n{}\n);\n", text);
}

auto placementsText(
    std::span<const SceneObject> objects
) -> std::string
{
    std::string text;

    for (const auto& object : objects)
    {
        if (object.isRemoved)
        {
            text += std::format("    {} = {{ removed = true; }};\n", object.name);
        }
        else if (object.isPlaced)
        {
            const auto& [move, turn, size] = object.placement;
            text += std::format(
                "    {} = {{ move = {}; turn = {}; size = {}; }};\n",
                object.name,
                toText(move),
                toText(turn),
                toText(size)
            );
        }
    }

    return text.empty() ? text : std::format("\nplacements = {{\n{}}};\n", text);
}

} // namespace

auto sceneText(
    const std::filesystem::path& base,
    const std::filesystem::path& folder,
    const Scene& scene,
    const SceneSource& source,
    std::span<const std::uint32_t> changedMaterials
) -> std::string
{
    const Writer writer(folder, scene, source);
    auto text = std::format(
        "include = [{}];\n\n{}\n{}\n{}",
        writer.pathOf(base),
        writer.image(),
        writer.camera(),
        writer.environment()
    );

    if (!changedMaterials.empty())
    {
        text += "\nmaterials = {\n";

        for (const auto index : changedMaterials)
        {
            text += writer.material(index);
        }

        text += "};\n";
    }

    return text + objectsText(scene.objects) + placementsText(scene.objects);
}

auto saveText(
    const std::filesystem::path& file, const std::string& text
) -> Result<void>
{
    std::ofstream stream(file);
    stream << text;
    stream.close();

    if (!stream)
    {
        return std::unexpected(Error{std::format("Cannot write {}", file.string())});
    }

    return {};
}

} // namespace raytracer
