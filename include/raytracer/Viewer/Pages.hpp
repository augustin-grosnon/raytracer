#ifndef RAYTRACER_VIEWER_PAGES_HPP
#define RAYTRACER_VIEWER_PAGES_HPP

#include "raytracer/Viewer/KeyMap.hpp"
#include "raytracer/Viewer/Thumbnails.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace raytracer
{

struct Selection
{
    std::optional<std::uint32_t> material;
    std::optional<std::uint32_t> object;
    std::optional<std::uint32_t> hoveredMaterial;
    std::optional<std::uint32_t> listedMaterial;
    bool isPickingFocus = false;
};

class ScenesPage
{
public:

    auto draw(Workspace& workspace) -> void;

    [[nodiscard]] auto thumbnails() -> Thumbnails&;

private:

    Thumbnails thumbnails_;
    std::array<char, 64> search_{};
    std::uint64_t shownFile_ = 0;
};

class ControlsPage
{
public:

    auto draw(KeyMap& keys) -> void;

    [[nodiscard]] auto isWaiting() const -> bool;

    auto stopWaiting() -> void;

    auto take(KeyMap& keys, int key) -> void;

private:

    std::optional<Action> waiting_;
    bool hasFailed_ = false;
};

auto drawCameraPage(Workspace& workspace, Selection& selection) -> void;

auto drawLightPage(Workspace& workspace, Selection& selection) -> void;

auto drawObjectsPage(Workspace& workspace, Selection& selection) -> void;

auto drawRenderPage(Workspace& workspace) -> void;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_PAGES_HPP
