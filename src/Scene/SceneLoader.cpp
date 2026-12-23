#include "raytracer/Scene/SceneLoader.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/MaterialReader.hpp"
#include "raytracer/Scene/Loading/ObjectReader.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Sky.hpp"

#include <algorithm>
#include <array>
#include <expected>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <libconfig.h++>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

auto readSky(
    const Setting& group
) -> Sky
{
    Sky sky;
    expectKeys(group, {"sunHeight", "sunSize", "haze"});
    readOptional(group, "sunHeight", sky.sunHeight, toFloat);
    readOptional(group, "sunSize", sky.sunSize, toPositive);
    readOptional(group, "haze", sky.haze, toFloat);

    if (sky.sunHeight < Sky::lowestSun || sky.sunHeight > 90)
    {
        throw SceneError(group, std::format("sunHeight goes from {} to 90", Sky::lowestSun));
    }

    if (sky.sunSize > Sky::widestSun)
    {
        throw SceneError(group, std::format("sunSize goes up to {}", Sky::widestSun));
    }

    if (sky.haze < 0)
    {
        throw SceneError(group, "haze cannot be negative");
    }

    return sky;
}

auto readSettings(
    LoadedScene& loaded, const FileResolver& files, const Setting& root
) -> void
{
    auto& [scene, source, _] = loaded;
    auto& settings = scene.settings;
    auto& camera = scene.camera;
    auto& environment = scene.environment;

    if (root.exists("image"))
    {
        static constexpr std::array toneMappings{
            std::pair{std::string_view("clip"), Display::ToneMapping::Clip},
            std::pair{std::string_view("aces"), Display::ToneMapping::Aces},
        };

        const auto& group = root["image"];
        expectKeys(
            group,
            {"width",
             "height",
             "samples",
             "depth",
             "noiseThreshold",
             "denoise",
             "exposure",
             "toneMapping"}
        );
        readOptional(group, "width", settings.size.width, toCount);
        readOptional(group, "height", settings.size.height, toCount);
        readOptional(group, "samples", settings.samples, toCount);
        readOptional(group, "depth", settings.depth, toCount);
        readOptional(group, "noiseThreshold", settings.noiseThreshold, toFloat);
        readOptional(group, "denoise", settings.denoise, toFlag);
        readOptional(group, "exposure", settings.display.exposure, toFloat);
        readOptional(
            group,
            "toneMapping",
            settings.display.toneMapping,
            [](const Setting& setting) -> Display::ToneMapping {
                return choose(setting, toneMappings);
            }
        );
    }

    if (root.exists("camera"))
    {
        const auto& group = root["camera"];
        expectKeys(
            group,
            {"position",
             "target",
             "up",
             "fieldOfView",
             "aperture",
             "blades",
             "focusDistance",
             "cut"}
        );
        readOptional(group, "position", camera.position, toVector);
        readOptional(group, "target", camera.target, toVector);
        readOptional(group, "up", camera.up, toVector);
        readOptional(group, "fieldOfView", camera.fieldOfView, toPositive);
        readOptional(group, "aperture", camera.aperture, toFloat);
        readOptional(group, "blades", camera.blades, toCount);
        readOptional(group, "cut", camera.cut, toFloat);
        readOptional(group, "focusDistance", camera.focusDistance, toPositive);

        if (camera.blades == 1 || camera.blades == 2)
        {
            throw SceneError(group, "blades must be at least 3");
        }

        if (camera.up == Vec3{})
        {
            throw SceneError(group, "the up vector cannot be 0");
        }

        if (camera.position == camera.target)
        {
            throw SceneError(group, "the camera position and target are the same");
        }
    }

    if (root.exists("environment"))
    {
        const auto& group = root["environment"];
        expectKeys(group, {"color", "image", "sky", "rotation"});

        readOptional(group, "rotation", environment.rotation, toFloat);

        if (group.exists("image"))
        {
            environment.color = Vec3{1};
            source.environmentImage = files.resolve(group["image"]);
            source.sky.reset();
            environment.image = unwrap(group["image"], loadHdrImage(source.environmentImage));
            environment.sun = {};
        }

        if (group.exists("sky"))
        {
            source.environmentImage.clear();
            source.sky = readSky(group["sky"]);
            environment = source.sky->paint(environment.rotation);
        }

        readOptional(group, "color", environment.color, toVector);
    }
}

class Loader
{
public:

    [[nodiscard]] auto load(
        const std::filesystem::path& path
    ) -> LoadedScene
    {
        read(path);
        readObjects();
        readPlacements();
        arrangeObjects(result_.scene, result_.source.original);

        if (result_.scene.facets.empty() && result_.scene.shapes.empty())
        {
            throw SceneError(std::format("{}: the scene has no objects", path.string()));
        }

        return std::move(result_);
    }

private:

    struct ObjectList
    {
        const Setting* objects = nullptr;
        std::filesystem::path folder;
    };

    auto read(
        const std::filesystem::path& path
    ) -> void
    {
        if (std::ranges::contains(result_.files, path))
        {
            throw SceneError(std::format("{}: included more than once", path.string()));
        }

        result_.files.push_back(path);

        auto& config = *configs_.emplace_back(std::make_unique<libconfig::Config>());
        config.setAutoConvert(true);

        try
        {
            config.readFile(path.c_str());
        }
        catch (const libconfig::ParseException& error)
        {
            throw SceneError(
                std::format("{}:{}: {}", path.string(), error.getLine(), error.getError())
            );
        }
        catch (const libconfig::FileIOException&)
        {
            throw SceneError(std::format("Cannot read scene {}", path.string()));
        }

        const auto outer = files_.enter(path.parent_path());
        const auto& root = config.getRoot();
        expectKeys(
            root,
            {"include", "image", "camera", "environment", "materials", "objects", "placements"}
        );

        if (root.exists("include"))
        {
            expectList(root["include"]);

            for (const auto& file : root["include"])
            {
                read(files_.resolve(file));
            }
        }

        readSettings(result_, files_, root);

        if (root.exists("materials"))
        {
            materials_.addNamed(root["materials"]);
        }

        if (root.exists("objects"))
        {
            expectList(root["objects"]);
            objectLists_.push_back({.objects = &root["objects"], .folder = path.parent_path()});
        }

        if (root.exists("placements"))
        {
            placements_.push_back(&root["placements"]);
        }

        static_cast<void>(files_.enter(outer));
    }

    auto readObjects() -> void
    {
        for (const auto& [objects, folder] : objectLists_)
        {
            static_cast<void>(files_.enter(folder));

            for (const auto& object : *objects)
            {
                objects_.read(object);
            }
        }
    }

    auto readPlacements() -> void
    {
        auto& objects = result_.scene.objects;

        for (const auto* const placements : placements_)
        {
            for (const auto& setting : *placements)
            {
                const auto object =
                    std::ranges::find(objects, setting.getName(), &SceneObject::name);

                if (object == objects.end())
                {
                    throw SceneError(
                        setting, std::format("no object is named \"{}\"", setting.getName())
                    );
                }

                expectKeys(setting, {"move", "turn", "size", "removed"});
                readOptional(setting, "move", object->placement.move, toVector);
                readOptional(setting, "turn", object->placement.turn, toFloat);
                readOptional(setting, "size", object->placement.size, toPositive);
                readOptional(setting, "removed", object->isRemoved, toFlag);
                object->isPlaced = true;
            }
        }
    }

    LoadedScene result_;
    std::vector<std::unique_ptr<libconfig::Config>> configs_;
    std::vector<ObjectList> objectLists_;
    std::vector<const Setting*> placements_;
    FileResolver files_;
    MaterialReader materials_{result_.scene, result_.source, files_};
    ObjectReader objects_{result_.scene, result_.source.original, files_, materials_};
};

} // namespace

auto loadScene(
    const std::filesystem::path& path
) -> Result<LoadedScene>
{
    try
    {
        return Loader().load(path);
    }
    catch (const SceneError& error)
    {
        return std::unexpected(Error{error.what()});
    }
    catch (const libconfig::ConfigException& error)
    {
        return std::unexpected(Error{std::format("{}: {}", path.string(), error.what())});
    }
}

auto addObject(
    Scene& scene, SceneSource& source, const std::string& definition
) -> Result<void>
{
    try
    {
        libconfig::Config config;
        config.setAutoConvert(true);
        config.readString(std::format("object = {};", definition));

        FileResolver files;
        static_cast<void>(files.enter(std::filesystem::current_path()));
        MaterialReader materials(scene, source, files);
        ObjectReader(scene, source.original, files, materials).read(config.getRoot()["object"]);
        scene.objects.back().definition = definition;
        arrangeObjects(scene, source.original);
        return {};
    }
    catch (const SceneError& error)
    {
        return std::unexpected(Error{error.what()});
    }
    catch (const libconfig::ConfigException& error)
    {
        return std::unexpected(Error{error.what()});
    }
}

} // namespace raytracer
