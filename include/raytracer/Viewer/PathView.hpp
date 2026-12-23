#ifndef RAYTRACER_VIEWER_PATHVIEW_HPP
#define RAYTRACER_VIEWER_PATHVIEW_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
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

// * the picture on screen, to draw over it.
struct Canvas
{
    ImDrawList* list = nullptr;
    ImVec2 corner;
    ImVec2 size;

    [[nodiscard]] auto extent() const -> Extent;
};

// * shows the camera and its film inside the scene, and follows paths of light step by step.
class PathView
{
public:

    PathView();

    // * the room that the view can fill.
    auto setArea(Workspace& workspace, Extent area) -> void;

    auto enter(Workspace& workspace, const Image<Rgba8>& picture) -> void;

    auto leave(Workspace& workspace) -> void;

    [[nodiscard]] auto isActive() const -> bool;

    [[nodiscard]] auto observer() -> FlyCamera&;

    auto applyObserver(Workspace& workspace) -> void;

    auto drawPage(Workspace& workspace) -> void;

    // * draws the paths over the picture, seen from the camera that made it.
    auto drawPaths(Workspace& workspace, const Camera& seenFrom, const Canvas& canvas) -> void;

    // * chooses the pixel at a place of the picture.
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
        FromLamps
    };

    struct Sight
    {
        const Explorer& explorer;
        CameraRays rays;
        Vec3 start;
        const Canvas& canvas;
    };

    // * a view from the side that holds the camera and what it sees.
    [[nodiscard]] auto framed(const Explorer& explorer) const -> Camera;

    [[nodiscard]] auto observerAlong(
        const Explorer& explorer, std::span<const Vec3> points, float slant, float rise
    ) const -> Camera;

    // * the share of the points that nothing hides from the observer.
    [[nodiscard]] static auto
    clearShare(const Explorer& explorer, std::span<const Vec3> points, const Camera& observer)
        -> float;

    // * a first path that shows a few bounces and finds light.
    [[nodiscard]] auto tellingSample(const Explorer& explorer) const -> std::uint32_t;

    auto refresh(Workspace& workspace) -> void;

    auto animate() -> void;

    auto drawSteps(Workspace& workspace) -> void;

    auto drawAverages() -> void;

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

    [[nodiscard]] static auto place(const Sight& sight, const Vec3& point) -> std::optional<ImVec2>;

    [[nodiscard]] auto filmPoint(float column, float row) const -> Vec3;

    // * where a line that leaves the scene stops on screen.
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
