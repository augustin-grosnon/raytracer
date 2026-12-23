#include "raytracer/Viewer/PathView.hpp"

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

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <imgui.h>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto filmShare = 0.22F;
constexpr auto filmColumns = 40;
constexpr auto secondsPerStep = 1.1F;

} // namespace

auto Canvas::extent() const -> Extent
{
    return {
        .width = std::max(1, static_cast<int>(size.x)),
        .height = std::max(1, static_cast<int>(size.y)),
    };
}

auto Canvas::pixelAt(
    ImVec2 place
) const -> Vec2
{
    return {.x = place.x - corner.x, .y = place.y - corner.y};
}

PathView::PathView()
    : observer_(Camera{})
{
}

auto PathView::isActive() const -> bool
{
    return isActive_;
}

auto PathView::observer() -> FlyCamera&
{
    return observer_;
}

auto PathView::enter(
    Workspace& workspace, const Image<Rgba8>& picture
) -> void
{
    const auto isSame = isActive_;
    isActive_ = true;
    camera_ = workspace.camera().camera();
    camera_.aperture = 0;
    const auto toTarget = camera_.target - camera_.position;
    reach_ = length(toTarget);

    const auto size = workspace.scene().settings.size;
    const Extent small{
        .width = filmColumns, .height = std::max(1, filmColumns * size.height / size.width)};
    film_ = CameraRays::from(camera_, small);
    picture_ = Image<Rgba8>(small);

    for (auto y = 0; y < small.height && !picture.pixels.empty(); ++y)
    {
        for (auto x = 0; x < small.width; ++x)
        {
            const auto column = ((2 * x) + 1) * picture.size.width / (2 * small.width);
            const auto row = ((2 * y) + 1) * picture.size.height / (2 * small.height);
            picture_[x, y] = picture[column, row];
        }
    }

    if (!isSame)
    {
        pixel_ = {
            .x = static_cast<float>(small.width) * 0.5F,
            .y = static_cast<float>(small.height) * 0.6F};
        isPlaying_ = true;
    }

    if (const auto* const explorer = workspace.explorer())
    {
        observer_ = FlyCamera(framed(*explorer));

        if (!isSame)
        {
            sample_ = tellingSample(*explorer);
        }
    }

    step_ = 0;
    share_ = 0;
    isStale_ = true;
    boxTree_.reset();
    applyObserver(workspace);
}

auto PathView::framed(
    const Explorer& explorer
) const -> Camera
{
    constexpr auto probes = 6;

    const auto width = static_cast<float>(picture_.size.width);
    const auto height = static_cast<float>(picture_.size.height);
    std::vector<Vec3> points{
        film_.origin,
        filmPoint(0, 0),
        filmPoint(width, 0),
        filmPoint(width, height),
        filmPoint(0, height),
    };

    for (auto row = 0; row <= probes; ++row)
    {
        for (auto column = 0; column <= probes; ++column)
        {
            const Vec2 pixel{
                .x = width * static_cast<float>(column) / probes,
                .y = height * static_cast<float>(row) / probes,
            };

            const auto sight = explorer.look(camera_, picture_.size, pixel);

            if (sight && length(sight->surface.point - film_.origin) < reach_ * 2)
            {
                points.push_back(sight->surface.point);
            }
        }
    }

    constexpr std::array sides{-1.0F, 1.0F};
    constexpr std::array slants{0.3F, 0.6F, 0.95F, 1.4F};
    constexpr std::array heights{0.35F, 0.6F, 0.9F};
    Camera best;
    auto bestScore = -1.0F;

    for (const auto side : sides)
    {
        for (const auto slant : slants)
        {
            for (const auto rise : heights)
            {
                const auto observer = observerAlong(explorer, points, side * slant, rise);
                const auto score = clearShare(explorer, points, observer) + (0.1F * slant);

                if (score > bestScore)
                {
                    bestScore = score;
                    best = observer;
                }
            }
        }
    }

    return best;
}

auto PathView::observerAlong(
    const Explorer& explorer, std::span<const Vec3> points, float slant, float rise
) const -> Camera
{
    constexpr auto fieldOfView = 40.0F;
    constexpr auto margin = 0.88F;
    const auto forward = normalize(camera_.target - camera_.position);
    const auto side = normalize(cross(forward, camera_.up));
    const auto axis = normalize(forward + (side * slant) - (cross(side, forward) * rise));
    const auto right = normalize(cross(axis, camera_.up));
    const auto up = cross(right, axis);

    const auto tangent = std::tan(fieldOfView * std::numbers::pi_v<float> / 360) * margin;
    const auto aspect = static_cast<float>(area_.width) / static_cast<float>(area_.height);
    const auto fit = [&](const Vec3& across, float slope) -> std::pair<float, float> {
        auto low = std::numeric_limits<float>::max();
        auto high = std::numeric_limits<float>::lowest();

        for (const auto& point : points)
        {
            const auto depth = dot(point, axis) * slope;
            const auto place = dot(point, across);
            high = std::max(high, place - depth);
            low = std::min(low, place + depth);
        }

        return {(high + low) / 2, (low - high) / (2 * slope)};
    };
    const auto [x, depthForWidth] = fit(right, tangent * aspect);
    const auto [y, depthForHeight] = fit(up, tangent);

    Camera observer = camera_;
    observer.position = (right * x) + (up * y) + (axis * std::min(depthForWidth, depthForHeight));
    const auto toCenter = dot((film_.origin + camera_.target) / 2 - observer.position, axis);
    observer.target = observer.position + (axis * toCenter);
    observer.fieldOfView = fieldOfView;
    observer.focusDistance = 0;
    observer.cut = 0;

    if (explorer.isHidden(camera_.position, observer.position))
    {
        observer.cut = length(camera_.position - observer.position) * 0.8F;
    }

    return observer;
}

auto PathView::clearShare(
    const Explorer& explorer, std::span<const Vec3> points, const Camera& observer
) -> float
{
    const auto axis = normalize(observer.target - observer.position);
    const auto isClear = [&](const Vec3& point) -> bool {
        const auto toPoint = point - observer.position;
        return !explorer.isHidden(
            point, observer.position + (toPoint * (observer.cut / dot(toPoint, axis)))
        );
    };
    return static_cast<float>(std::ranges::count_if(points, isClear)) /
           static_cast<float>(points.size());
}

auto PathView::tellingSample(
    const Explorer& explorer
) const -> std::uint32_t
{
    constexpr auto tries = 24U;

    for (auto sample = 0U; sample < tries; ++sample)
    {
        const auto story = explorer.cameraPath(camera_, picture_.size, pixel_, filmShare, sample);
        const auto bounces = std::ranges::count(story.steps, StoryEvent::Hit, &StoryStep::event);

        if (bounces >= 2 && bounces <= 3 && largest(story.color) > 0)
        {
            return sample;
        }
    }

    return 0;
}

auto PathView::setArea(
    Workspace& workspace, Extent area
) -> void
{
    if (area_ != area)
    {
        area_ = area;

        if (isActive_)
        {
            applyObserver(workspace);
        }
    }
}

auto PathView::leave(
    Workspace& workspace
) -> void
{
    if (std::exchange(isActive_, false))
    {
        workspace.stopObserving();
    }
}

auto PathView::applyObserver(
    Workspace& workspace
) -> void
{
    workspace.observe(observer_.camera(), area_);
}

auto PathView::isAnimated() const -> bool
{
    return isActive_ && (isPlaying_ || share_ < 1);
}

auto PathView::stepCount() const -> std::size_t
{
    switch (lesson_)
    {
    case Lesson::OnePath:
    case Lesson::FromLamps:
        return stories_.empty() ? 0 : stories_.front().steps.size();
    case Lesson::Boxes:
        return boxLevels_.size();
    case Lesson::ManyPaths:
        break;
    }

    return 0;
}

auto PathView::step(
    int count
) -> void
{
    if (stepCount() == 0)
    {
        return;
    }

    const auto last = static_cast<std::ptrdiff_t>(stepCount()) - 1;
    const auto next = static_cast<std::ptrdiff_t>(step_) + count;
    share_ = count > 0 && next <= last ? 0.0F : 1.0F;
    step_ = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(next, 0, last));
}

auto PathView::togglePlay() -> void
{
    isPlaying_ = !isPlaying_;

    if (isPlaying_ && step_ + 1 >= stepCount())
    {
        step_ = 0;
        share_ = 0;
    }
}

auto PathView::animate() -> void
{
    if (stepCount() == 0)
    {
        return;
    }

    share_ = std::min(share_ + (ImGui::GetIO().DeltaTime / (secondsPerStep * 0.6F)), 1.7F);

    if (!isPlaying_ || share_ < 1.65F)
    {
        return;
    }

    if (step_ + 1 < stepCount())
    {
        ++step_;
        share_ = 0;
    }
    else
    {
        isPlaying_ = false;
    }
}

auto PathView::refresh(
    Workspace& workspace
) -> void
{
    const auto* const explorer = workspace.explorer();

    if (!std::exchange(isStale_, false) || explorer == nullptr)
    {
        return;
    }

    stories_.clear();
    boxLevels_.clear();

    if (lesson_ == Lesson::Boxes)
    {
        refreshBoxes(*explorer);
        return;
    }

    if (lesson_ == Lesson::FromLamps)
    {
        stories_ = explorer->lampPaths(
            camera_, picture_.size, sample_ * 4096, static_cast<std::size_t>(pathCount_)
        );

        const auto shortest =
            std::ranges::min_element(stories_, {}, [](const PathStory& story) -> std::size_t {
                return story.steps.size();
            });

        if (shortest != stories_.end())
        {
            std::iter_swap(stories_.begin(), shortest);
        }

        return;
    }

    const auto count = lesson_ == Lesson::OnePath ? 1 : pathCount_;

    for (auto index = 0; index < count; ++index)
    {
        stories_.push_back(explorer->cameraPath(
            camera_, picture_.size, pixel_, filmShare, sample_ + static_cast<std::uint32_t>(index)
        ));
    }
}

auto PathView::refreshBoxes(
    const Explorer& explorer
) -> void
{
    if (!boxTree_)
    {
        boxTree_.emplace(explorer.scene().scene);
    }

    const Vec2 middle{.x = std::floor(pixel_.x) + 0.5F, .y = std::floor(pixel_.y) + 0.5F};
    const auto ray = film_.through(middle, {.x = 0, .y = 0});
    const auto sight = explorer.look(camera_, picture_.size, middle);
    const auto farthest =
        sight ? length(sight->surface.point - ray.origin) : std::numeric_limits<float>::infinity();
    boxRayEnd_ = sight ? sight->surface.point : ray.at(reach_ * 2.5F);
    boxLevels_ = boxTree_->levelsAlong(ray, farthest);
}

auto PathView::click(
    Workspace& workspace, const Camera& seenFrom, const Canvas& canvas, ImVec2 place
) -> void
{
    const auto* const explorer = workspace.explorer();

    if (explorer == nullptr)
    {
        return;
    }

    const auto size = canvas.extent();
    const auto rays = CameraRays::from(seenFrom, size);
    const auto ray = rays.through(canvas.pixelAt(place), {.x = 0, .y = 0});
    const auto choose = [&](const Vec2& pixel) -> bool {
        const auto isInside = pixel.x >= 0 && pixel.y >= 0 &&
                              pixel.x < static_cast<float>(picture_.size.width) &&
                              pixel.y < static_cast<float>(picture_.size.height);

        if (isInside)
        {
            pixel_ = pixel;
            step_ = 0;
            share_ = 0;
            isPlaying_ = lesson_ == Lesson::OnePath || lesson_ == Lesson::Boxes;
            isStale_ = true;
        }

        return isInside;
    };

    const auto forward = cross(film_.stepX, film_.stepY);
    const auto along = dot(ray.direction, forward);
    const auto toFilm = dot((film_.corner * filmShare) + film_.origin - ray.origin, forward);

    if (along != 0 && toFilm / along > 0)
    {
        const auto onFilm =
            ((ray.origin + (ray.direction * (toFilm / along)) - film_.origin) / filmShare) -
            film_.corner;

        if (choose(
                {.x = dot(onFilm, film_.stepX) / dot(film_.stepX, film_.stepX),
                 .y = dot(onFilm, film_.stepY) / dot(film_.stepY, film_.stepY)}
            ))
        {
            return;
        }
    }

    const auto sight = explorer->look(seenFrom, size, canvas.pixelAt(place));

    if (const auto pixel = sight ? film_.project(sight->surface.point) : std::nullopt)
    {
        choose(*pixel);
    }
}

auto PathView::filmPoint(
    float column, float row
) const -> Vec3
{
    return film_.origin +
           ((film_.corner + (film_.stepX * column) + (film_.stepY * row)) * filmShare);
}

} // namespace raytracer
