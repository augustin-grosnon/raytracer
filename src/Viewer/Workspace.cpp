#include "raytracer/Viewer/Workspace.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Gltf.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/SceneWriter.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/LiveRenderer.hpp"
#include "raytracer/Viewer/Viewer.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

using std::chrono::milliseconds;
using std::chrono::seconds;
using FileTime = std::filesystem::file_time_type;

constexpr auto checkDelay = milliseconds(500);
constexpr auto noticeDuration = seconds(4);

auto latestChange(
    const std::vector<std::filesystem::path>& files
) -> FileTime
{
    auto latest = FileTime::min();

    for (const auto& file : files)
    {
        std::error_code error;

        if (const auto time = std::filesystem::last_write_time(file, error); !error)
        {
            latest = std::max(latest, time);
        }
    }

    return latest;
}

auto freeName(
    const std::filesystem::path& scene
) -> std::filesystem::path
{
    for (auto number = 1;; ++number)
    {
        auto file = scene;
        file.replace_filename(std::format("{}-edit-{}.cfg", scene.stem().string(), number));

        if (!std::filesystem::exists(file))
        {
            return file;
        }
    }
}

} // namespace

Workspace::Workspace(
    ViewRequest request, LiveRenderer& live
)
    : request_(std::move(request))
    , live_(live)
{
    load(false);
}

auto Workspace::open(
    std::size_t index
) -> void
{
    request_.scenes.current = index;
    load(false);
}

auto Workspace::openFile(
    const std::filesystem::path& file
) -> void
{
    const auto known = request_.scenes.find(file);
    open(known ? *known : request_.scenes.add(file));
}

auto Workspace::openNext(
    int step
) -> void
{
    const auto count = static_cast<std::ptrdiff_t>(request_.scenes.files.size());
    const auto next = static_cast<std::ptrdiff_t>(request_.scenes.current) + step + count;
    open(static_cast<std::size_t>(next % count));
}

auto Workspace::load(
    bool keepsCamera
) -> void
{
    const auto& file = request_.scenes.files[request_.scenes.current];
    auto loaded = loadScene(file);

    if (!loaded)
    {
        loaded_.files = {file};
        lastChange_ = latestChange(loaded_.files);
        notify(loaded.error().message, true);
        return;
    }

    loaded_ = *std::move(loaded);
    request_.applyOverrides(loaded_.scene.settings);
    lastChange_ = latestChange(loaded_.files);
    firstEnvironment_ = loaded_.scene.environment;
    firstCamera_ = loaded_.scene.camera;
    reach_ = length(firstCamera_.target - firstCamera_.position);
    changedMaterials_.clear();
    prepared_.reset();
    explorer_.reset();
    observer_.reset();

    if (!keepsCamera || !hasMoved_)
    {
        camera_ = FlyCamera(firstCamera_);
        speed_ = reach_;
        hasMoved_ = false;
    }

    loaded_.scene.camera = camera_.camera();
    fileNumber_ = live_.open(std::make_shared<const Scene>(loaded_.scene));
    history_.restart(edits());
    isEdited_ = false;
}

auto Workspace::edits() const -> Edits
{
    const auto& [scene, source, _] = loaded_;

    return {
        .settings = scene.settings,
        .textures = scene.textures,
        .materials = scene.materials,
        .objects = scene.objects,
        .materialNames = source.materialNames,
        .changedMaterials = changedMaterials_,
        .sky = source.sky,
        .surroundings = scene.environment.color,
        .rotation = scene.environment.rotation,
        .hasPhoto = scene.environment.image && !source.sky,
    };
}

auto Workspace::restore(
    const Edits& edits
) -> void
{
    auto& [scene, source, _] = loaded_;
    scene.settings = edits.settings;
    scene.textures = edits.textures;
    scene.materials = edits.materials;
    scene.objects = edits.objects;
    source.materialNames = edits.materialNames;
    changedMaterials_ = edits.changedMaterials;
    source.sky = edits.sky;

    if (source.sky)
    {
        scene.environment = source.sky->paint(edits.rotation);
    }
    else
    {
        scene.environment = edits.hasPhoto ? firstEnvironment_ : Environment{};
    }

    scene.environment.color = edits.surroundings;
    scene.environment.rotation = edits.rotation;
    arrangeObjects(scene, source.original);
    applyScene();
    sendQuality();
    isEdited_ = false;
}

auto Workspace::recordEdits() -> void
{
    if (std::exchange(isEdited_, false))
    {
        history_.record(edits());
    }
}

auto Workspace::canUndo() const -> bool
{
    return isEdited_ || history_.canUndo();
}

auto Workspace::canRedo() const -> bool
{
    return !isEdited_ && history_.canRedo();
}

auto Workspace::undo() -> void
{
    recordEdits();

    if (history_.canUndo())
    {
        restore(history_.undo());
    }
}

auto Workspace::redo() -> void
{
    if (canRedo())
    {
        restore(history_.redo());
    }
}

auto Workspace::hasObject(
    std::uint32_t object
) const -> bool
{
    const auto& objects = loaded_.scene.objects;
    return object < objects.size() && !objects[object].isRemoved;
}

auto Workspace::materialOf(
    std::uint32_t object
) const -> std::uint32_t
{
    return loaded_.source.original.materialOf(loaded_.scene.objects[object]);
}

auto Workspace::canRemoveObject() const -> bool
{
    return std::ranges::count(loaded_.scene.objects, false, &SceneObject::isRemoved) > 1;
}

auto Workspace::freePlace() -> Vec3
{
    const auto& camera = camera_.camera();
    const auto* const seen = explorer();

    if (seen != nullptr)
    {
        constexpr Extent size{.width = 1, .height = 1};

        if (const auto sight = seen->look(camera, size, {.x = 0.5F, .y = 0.5F}))
        {
            return sight->surface.point;
        }
    }

    return camera.target;
}

auto Workspace::standOn(
    std::uint32_t object, const Vec3& place, float largestSide
) -> void
{
    auto& placed = loaded_.scene.objects[object];
    const auto bounds = loaded_.source.original.boundsOf(placed);
    const auto size = largestSide / largest(bounds.extent());
    const Vec3 foot{bounds.center().x, bounds.lower.y, bounds.center().z};
    placed.placement = {
        .move = place - placed.center - ((foot - placed.center) * size),
        .size = size,
    };
    applyPlacement(object);
}

auto Workspace::addObject(
    const std::string& definition
) -> std::optional<std::uint32_t>
{
    constexpr auto shareOfView = 0.15F;
    const auto place = freePlace();
    const auto added = raytracer::addObject(loaded_.scene, loaded_.source, definition);

    if (!added)
    {
        notify(added.error().message, true);
        return std::nullopt;
    }

    const auto object = static_cast<std::uint32_t>(loaded_.scene.objects.size() - 1);
    standOn(object, place, length(place - camera_.camera().position) * shareOfView);
    return object;
}

auto Workspace::addMesh(
    const std::filesystem::path& file
) -> std::optional<std::uint32_t>
{
    const auto* const material = isGltf(file) ? "" : R"( material = { type = "diffuse"; };)";
    return addObject(
        std::format(
            R"({{ type = "mesh"; path = "{}";{} }})",
            std::filesystem::absolute(file).generic_string(),
            material
        )
    );
}

auto Workspace::duplicateObject(
    std::uint32_t object
) -> std::optional<std::uint32_t>
{
    auto& [scene, source, _] = loaded_;
    const auto definition =
        std::format(R"({{ type = "copy"; of = "{}"; }})", scene.objects[object].name);

    if (const auto added = raytracer::addObject(scene, source, definition); !added)
    {
        notify(added.error().message, true);
        return std::nullopt;
    }

    auto& copy = scene.objects.back();
    const auto width = source.original.boundsOf(copy).extent().x * copy.placement.size;
    copy.placement.move.x += std::clamp(width * 1.1F, reach_ * 0.05F, reach_ * 0.5F);

    const auto index = static_cast<std::uint32_t>(scene.objects.size() - 1);
    applyPlacement(index);
    return index;
}

auto Workspace::removeObject(
    std::uint32_t object
) -> void
{
    if (canRemoveObject())
    {
        loaded_.scene.objects[object].isRemoved = true;
        arrangeObjects(loaded_.scene, loaded_.source.original);
        applyScene();
    }
}

auto Workspace::reloadIfChanged() -> void
{
    const auto now = Clock::now();

    if (now - lastCheck_ < checkDelay)
    {
        return;
    }

    lastCheck_ = now;

    if (const auto change = latestChange(loaded_.files); change != lastChange_)
    {
        load(true);
    }
}

auto Workspace::files() const -> const std::vector<std::filesystem::path>&
{
    return request_.scenes.files;
}

auto Workspace::current() const -> std::size_t
{
    return request_.scenes.current;
}

auto Workspace::name() const -> std::string
{
    return request_.scenes.files[request_.scenes.current].stem().string();
}

auto Workspace::scene() -> Scene&
{
    return loaded_.scene;
}

auto Workspace::source() -> SceneSource&
{
    return loaded_.source;
}

auto Workspace::firstEnvironment() const -> const Environment&
{
    return firstEnvironment_;
}

auto Workspace::applyMaterial(
    std::uint32_t index
) -> void
{
    changedMaterials_.insert(index);
    applyScene();
}

auto Workspace::applyPlacement(
    std::uint32_t object
) -> void
{
    auto& placed = loaded_.scene.objects[object];
    placed.isPlaced = true;
    placeObject(loaded_.scene, loaded_.source.original, placed);
    applyScene();
}

auto Workspace::applyScene() -> void
{
    isEdited_ = true;
    live_.edit(std::make_shared<const Scene>(loaded_.scene));
}

auto Workspace::applySky() -> void
{
    auto& environment = loaded_.scene.environment;

    if (loaded_.source.sky)
    {
        const auto color = environment.color;
        environment = loaded_.source.sky->paint(environment.rotation);
        environment.color = color;
    }

    applyScene();
}

auto Workspace::applyQuality() -> void
{
    isEdited_ = true;
    sendQuality();
}

auto Workspace::sendQuality() -> void
{
    auto settings = loaded_.scene.settings;

    if (observer_)
    {
        settings.size = observer_->size;
    }

    live_.setQuality(settings);
}

auto Workspace::applyCamera() -> void
{
    hasMoved_ = true;
    loaded_.scene.camera = camera_.camera();
    live_.look(shownCamera());
}

auto Workspace::camera() -> FlyCamera&
{
    return camera_;
}

auto Workspace::resetCamera() -> void
{
    camera_ = FlyCamera(firstCamera_);
    applyCamera();
    hasMoved_ = false;
}

auto Workspace::observe(
    const Camera& observer, Extent size
) -> void
{
    const auto isResized = !observer_ || observer_->size != size;
    observer_ = {.camera = observer, .size = size};

    if (isResized)
    {
        sendQuality();
    }

    live_.look(observer);
}

auto Workspace::stopObserving() -> void
{
    observer_.reset();
    sendQuality();
    live_.look(shownCamera());
}

auto Workspace::shownCamera() const -> Camera
{
    return observer_ ? observer_->camera : camera_.camera();
}

auto Workspace::speed() -> float&
{
    return speed_;
}

auto Workspace::reach() const -> float
{
    return reach_;
}

auto Workspace::saveImage() -> void
{
    const auto image = live_.image();

    if (image.pixels.empty())
    {
        return;
    }

    const auto output = request_.outputOf(request_.scenes.files[request_.scenes.current]);
    const auto saved = raytracer::saveImage(image, loaded_.scene.settings.display, output);
    notify(saved ? "Saved " + output.string() : saved.error().message, !saved);
}

auto Workspace::saveScene() -> void
{
    const auto base = std::filesystem::absolute(request_.scenes.files[request_.scenes.current]);
    const auto file = freeName(base);
    const std::vector<std::uint32_t> materials(changedMaterials_.begin(), changedMaterials_.end());
    const auto text = sceneText(base, file.parent_path(), loaded_.scene, loaded_.source, materials);
    const auto saved = saveText(file, text);
    notify(saved ? "Saved " + file.filename().string() : saved.error().message, !saved);

    if (saved)
    {
        auto listed = request_.scenes.files[request_.scenes.current];
        listed.replace_filename(file.filename());
        static_cast<void>(request_.scenes.add(listed));
    }
}

auto Workspace::isOnCpu() const -> bool
{
    return request_.device.kind == DeviceKind::Cpu;
}

auto Workspace::useCpu(
    bool isCpu
) -> void
{
    request_.device.kind = isCpu ? DeviceKind::Cpu : DeviceKind::Automatic;
    live_.setDevice(request_.device.kind);
}

auto Workspace::explorer() -> const Explorer*
{
    if (auto prepared = live_.takeScene())
    {
        prepared_ = std::move(prepared);
        explorer_.reset();
    }

    if (!explorer_ && prepared_)
    {
        explorer_ = std::make_unique<Explorer>(prepared_);
    }

    return explorer_.get();
}

auto Workspace::live() -> LiveRenderer&
{
    return live_;
}

auto Workspace::fileNumber() const -> std::uint64_t
{
    return fileNumber_;
}

auto Workspace::notify(
    const std::string& notice, bool isError
) -> void
{
    notice_ = {.text = notice, .end = Clock::now() + noticeDuration, .isError = isError};
}

auto Workspace::notice() const -> const Notice&
{
    return notice_;
}

} // namespace raytracer
