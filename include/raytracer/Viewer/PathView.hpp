#ifndef RAYTRACER_VIEWER_PATHVIEW_HPP
#define RAYTRACER_VIEWER_PATHVIEW_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Viewer/BoxTree.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/PathStory.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <cstddef>
#include <cstdint>
#include <imgui.h>
#include <optional>
#include <span>
#include <vector>

namespace raytracer
{

struct Canvas
{
    ImDrawList* list = nullptr;
    ImVec2 corner;
    ImVec2 size;

    [[nodiscard]] auto extent() const -> Extent;

    [[nodiscard]] auto pixelAt(ImVec2 place) const -> Vec2;
};

class PathView
{
public:

    PathView();

    auto setArea(Workspace& workspace, Extent area) -> void;

    auto enter(Workspace& workspace, const Image<Rgba8>& picture) -> void;

    auto leave(Workspace& workspace) -> void;

    [[nodiscard]] auto isActive() const -> bool;

    [[nodiscard]] auto observer() -> FlyCamera&;

    auto applyObserver(Workspace& workspace) -> void;

    auto drawPage(Workspace& workspace) -> void;

    auto drawPaths(Workspace& workspace, const Camera& seenFrom, const Canvas& canvas) -> void;

    auto click(Workspace& workspace, const Camera& seenFrom, const Canvas& canvas, ImVec2 place)
        -> void;

    auto step(int count) -> void;

    auto togglePlay() -> void;

    [[nodiscard]] auto isAnimated() const -> bool;

private:

    enum class Lesson : std::uint8_t
    {
        OnePath,
        ManyPaths,
        FromLamps,
        Boxes
    };

    struct Sight
    {
        const Explorer& explorer;
        CameraRays rays;
        Vec3 start;
        const Canvas& canvas;
    };

    [[nodiscard]] auto framed(const Explorer& explorer) const -> Camera;

    [[nodiscard]] auto observerAlong(
        const Explorer& explorer, std::span<const Vec3> points, float slant, float rise
    ) const -> Camera;

    [[nodiscard]] static auto
    clearShare(const Explorer& explorer, std::span<const Vec3> points, const Camera& observer)
        -> float;

    [[nodiscard]] auto tellingSample(const Explorer& explorer) const -> std::uint32_t;

    auto refresh(Workspace& workspace) -> void;

    auto refreshBoxes(const Explorer& explorer) -> void;

    [[nodiscard]] auto stepCount() const -> std::size_t;

    auto animate() -> void;

    auto drawSteps(Workspace& workspace) -> void;

    auto drawAverages() -> void;

    auto drawBoxLevels() -> void;

    auto drawBoxes(const Sight& sight) const -> void;

    auto drawCamera(const Sight& sight) const -> void;

    auto drawStep(const Sight& sight, const StoryStep& step, float share, bool isCurrent) const
        -> void;

    auto drawFaint(const Sight& sight, const PathStory& story) const -> void;

    static auto drawLine(
        const Sight& sight,
        const Vec3& from,
        const Vec3& to,
        ImU32 color,
        float width,
        bool isDashed
    ) -> void;

    [[nodiscard]] static auto visibleColor(const Vec3& carried) -> Vec3;

    [[nodiscard]] static auto place(const Sight& sight, const Vec3& point) -> std::optional<ImVec2>;

    [[nodiscard]] auto filmPoint(float column, float row) const -> Vec3;

    [[nodiscard]] auto shortened(const Vec3& from, const Vec3& to) const -> Vec3;

    FlyCamera observer_;
    Camera camera_;
    CameraRays film_;
    Image<Rgba8> picture_;
    Vec2 pixel_{.x = 0, .y = 0};
    Extent area_{.width = 1280, .height = 720};
    float reach_ = 1;

    Lesson lesson_ = Lesson::OnePath;
    std::vector<PathStory> stories_;
    std::optional<BoxTree> boxTree_;
    std::vector<BoxLevel> boxLevels_;
    Vec3 boxRayEnd_;
    std::uint32_t sample_ = 0;
    int pathCount_ = 32;
    std::size_t step_ = 0;
    std::size_t shownStep_ = 0;
    float share_ = 1;
    bool isActive_ = false;
    bool isPlaying_ = false;
    bool isStale_ = true;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_PATHVIEW_HPP
