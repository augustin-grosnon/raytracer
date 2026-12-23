#ifndef RAYTRACER_VIEWER_WORKSPACE_HPP
#define RAYTRACER_VIEWER_WORKSPACE_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Scene/SceneSource.hpp"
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

// * the open scene with its edits, and what the interface can do with it.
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

    // * the environment as the file describes it.
    [[nodiscard]] auto firstEnvironment() const -> const Environment&;

    auto applyMaterial(std::uint32_t index) -> void;

    auto applyScene() -> void;

    auto applySky() -> void;

    auto applyQuality() -> void;

    auto applyCamera() -> void;

    [[nodiscard]] auto camera() -> FlyCamera&;

    auto resetCamera() -> void;

    // * shows the scene from somewhere else, without moving its camera.
    auto observe(const Camera& observer, Extent size) -> void;

    auto stopObserving() -> void;

    // * how far the camera moves in a second.
    [[nodiscard]] auto speed() -> float&;

    // * the usual distance between the camera and what it looks at.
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

    auto load(bool keepsCamera) -> void;

    [[nodiscard]] auto shownCamera() const -> Camera;

    ViewRequest request_;
    LiveRenderer& live_;
    LoadedScene loaded_;
    Environment firstEnvironment_;
    Camera firstCamera_;
    FlyCamera camera_{Camera{}};
    std::optional<Observer> observer_;
    std::set<std::uint32_t> changedMaterials_;
    std::shared_ptr<const PreparedScene> prepared_;
    std::unique_ptr<Explorer> explorer_;
    std::filesystem::file_time_type lastChange_;
    Clock::time_point lastCheck_;
    Notice notice_;
    std::uint64_t fileNumber_ = 0;
    float speed_ = 1;
    float reach_ = 1;
    bool hasMoved_ = false;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WORKSPACE_HPP
