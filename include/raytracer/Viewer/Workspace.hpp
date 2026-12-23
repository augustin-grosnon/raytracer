#ifndef RAYTRACER_VIEWER_WORKSPACE_HPP
#define RAYTRACER_VIEWER_WORKSPACE_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/SceneSource.hpp"
#include "raytracer/Scene/Sky.hpp"
#include "raytracer/Scene/Texture.hpp"
#include "raytracer/Viewer/EditHistory.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/LiveRenderer.hpp"
#include "raytracer/Viewer/Viewer.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace raytracer
{

class Workspace
{
public:

    using Clock = std::chrono::steady_clock;

    Workspace(ViewRequest request, LiveRenderer& live);

    auto open(std::size_t index) -> void;

    auto openFile(const std::filesystem::path& file) -> void;

    auto openNext(int step) -> void;

    auto reloadIfChanged() -> void;

    [[nodiscard]] auto files() const -> const std::vector<std::filesystem::path>&;

    [[nodiscard]] auto current() const -> std::size_t;

    [[nodiscard]] auto name() const -> std::string;

    // * the scene to edit. The functions below apply the edits.
    [[nodiscard]] auto scene() -> Scene&;

    [[nodiscard]] auto source() -> SceneSource&;

    [[nodiscard]] auto firstEnvironment() const -> const Environment&;

    // * the edits since the last call become one step to undo.
    auto recordEdits() -> void;

    [[nodiscard]] auto canUndo() const -> bool;

    [[nodiscard]] auto canRedo() const -> bool;

    auto undo() -> void;

    auto redo() -> void;

    [[nodiscard]] auto hasObject(std::uint32_t object) const -> bool;

    [[nodiscard]] auto materialOf(std::uint32_t object) const -> std::uint32_t;

    [[nodiscard]] auto canRemoveObject() const -> bool;

    // * stands on what the middle of the image shows. The definition is written like in a file.
    auto addObject(const std::string& definition) -> std::optional<std::uint32_t>;

    auto addMesh(const std::filesystem::path& file) -> std::optional<std::uint32_t>;

    auto duplicateObject(std::uint32_t object) -> std::optional<std::uint32_t>;

    auto removeObject(std::uint32_t object) -> void;

    auto applyMaterial(std::uint32_t index) -> void;

    auto applyPlacement(std::uint32_t object) -> void;

    auto applyScene() -> void;

    auto applySky() -> void;

    auto applyQuality() -> void;

    auto applyCamera() -> void;

    [[nodiscard]] auto camera() -> FlyCamera&;

    auto resetCamera() -> void;

    auto observe(const Camera& observer, Extent size) -> void;

    auto stopObserving() -> void;

    [[nodiscard]] auto speed() -> float&;

    [[nodiscard]] auto reach() const -> float;

    auto saveImage() -> void;

    auto saveScene() -> void;

    [[nodiscard]] auto isOnCpu() const -> bool;

    auto useCpu(bool isCpu) -> void;

    [[nodiscard]] auto explorer() -> const Explorer*;

    [[nodiscard]] auto live() -> LiveRenderer&;

    [[nodiscard]] auto fileNumber() const -> std::uint64_t;

    auto notify(const std::string& notice, bool isError = false) -> void;

    struct Notice
    {
        std::string text;
        Clock::time_point end;
        bool isError = false;
    };

    [[nodiscard]] auto notice() const -> const Notice&;

private:

    struct Observer
    {
        Camera camera;
        Extent size;
    };

    struct Edits
    {
        RenderSettings settings;
        std::vector<Texture> textures;
        std::vector<Material> materials;
        std::vector<SceneObject> objects;
        std::vector<std::string> materialNames;
        std::set<std::uint32_t> changedMaterials;
        std::optional<Sky> sky;
        Vec3 surroundings;
        float rotation = 0;
        bool hasPhoto = false;
    };

    auto load(bool keepsCamera) -> void;

    [[nodiscard]] auto edits() const -> Edits;

    auto restore(const Edits& edits) -> void;

    auto sendQuality() -> void;

    [[nodiscard]] auto freePlace() -> Vec3;

    auto standOn(std::uint32_t object, const Vec3& place, float largestSide) -> void;

    [[nodiscard]] auto shownCamera() const -> Camera;

    ViewRequest request_;
    LiveRenderer& live_;
    LoadedScene loaded_;
    Environment firstEnvironment_;
    Camera firstCamera_;
    FlyCamera camera_{Camera{}};
    std::optional<Observer> observer_;
    std::set<std::uint32_t> changedMaterials_;
    EditHistory<Edits> history_;
    std::shared_ptr<const PreparedScene> prepared_;
    std::unique_ptr<Explorer> explorer_;
    std::filesystem::file_time_type lastChange_;
    Clock::time_point lastCheck_;
    Notice notice_;
    std::uint64_t fileNumber_ = 0;
    float speed_ = 1;
    float reach_ = 1;
    bool hasMoved_ = false;
    bool isEdited_ = false;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WORKSPACE_HPP
