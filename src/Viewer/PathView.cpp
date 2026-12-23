#include "raytracer/Viewer/PathView.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/PathStory.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <imgui.h>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto filmShare = 0.22F;
constexpr auto filmColumns = 40;
constexpr auto secondsPerStep = 1.1F;
constexpr auto lampPathsLimit = 400;

// * a path keeps its hue on screen, but never gets too dark to be seen.
auto visibleColor(
    const Vec3& carried
) -> Vec3
{
    const auto brightest = largest(carried);
    return brightest > 0 ? (carried / brightest * 0.9F) + Vec3{0.06F} : Vec3{0.35F};
}

auto percent(
    float value
) -> std::string
{
    return std::format("{:.0f}%", value * 100);
}

auto lightText(
    const Vec3& light
) -> std::string
{
    const auto level = luminance(light);
    return level < 0.005F ? "almost no light" : std::format("light +{:.2f}", level);
}

auto turnText(
    StoryTurn turn
) -> std::string
{
    switch (turn)
    {
    case StoryTurn::Mirror:
        return "Reflects like in a mirror";
    case StoryTurn::Through:
        return "Goes through";
    case StoryTurn::Random:
        break;
    }

    return "Bounces in a random direction";
}

auto swatch(
    ImDrawList& canvas, ImVec2 corner, float side, const Vec3& color
) -> void
{
    const ImVec2 end{corner.x + side, corner.y + side};
    canvas.AddRectFilled(corner, end, screenColor(color), scaled(2));
    canvas.AddRect(corner, end, colorOf(palette::line), scaled(2));
}

} // namespace

auto Canvas::extent() const -> Extent
{
    return {
        .width = std::max(1, static_cast<int>(size.x)),
        .height = std::max(1, static_cast<int>(size.y)),
    };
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

    // * a small picture, so its pixels show on the film.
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

            const auto surface = explorer.look(camera_, picture_.size, pixel);

            if (surface && length(surface->point - film_.origin) < reach_ * 2)
            {
                points.push_back(surface->point);
            }
        }
    }

    // * from the side is best to see the path, but not from behind a wall.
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

    // * the closest place on this axis that sees every point.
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

    // * walls between the observer and the camera would hide everything.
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

auto PathView::step(
    int count
) -> void
{
    if (stories_.empty() || lesson_ == Lesson::ManyPaths)
    {
        return;
    }

    const auto last = static_cast<std::ptrdiff_t>(stories_.front().steps.size()) - 1;
    const auto next = static_cast<std::ptrdiff_t>(step_) + count;
    share_ = count > 0 && next <= last ? 0.0F : 1.0F;
    step_ = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(next, 0, last));
}

auto PathView::togglePlay() -> void
{
    isPlaying_ = !isPlaying_;

    if (isPlaying_ && !stories_.empty() && step_ + 1 >= stories_.front().steps.size())
    {
        step_ = 0;
        share_ = 0;
    }
}

auto PathView::animate() -> void
{
    if (stories_.empty() || lesson_ == Lesson::ManyPaths)
    {
        return;
    }

    share_ = std::min(share_ + (ImGui::GetIO().DeltaTime / (secondsPerStep * 0.6F)), 1.7F);

    if (!isPlaying_ || share_ < 1.65F)
    {
        return;
    }

    if (step_ + 1 < stories_.front().steps.size())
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

    if (lesson_ == Lesson::FromLamps)
    {
        stories_ = explorer->lampPaths(
            camera_, picture_.size, sample_ * 4096, static_cast<std::size_t>(pathCount_)
        );

        // * the path to follow is one of the simplest.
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
    const auto ray = rays.through(
        {.x = place.x - canvas.corner.x, .y = place.y - canvas.corner.y}, {.x = 0, .y = 0}
    );
    const auto choose = [&](const Vec2& pixel) -> bool {
        const auto isInside = pixel.x >= 0 && pixel.y >= 0 &&
                              pixel.x < static_cast<float>(picture_.size.width) &&
                              pixel.y < static_cast<float>(picture_.size.height);

        if (isInside)
        {
            pixel_ = pixel;
            step_ = 0;
            share_ = 0;
            isPlaying_ = lesson_ == Lesson::OnePath;
            isStale_ = true;
        }

        return isInside;
    };

    // * the film first, then the place of the scene that the camera sees.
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

    const auto surface = explorer->look(
        seenFrom, size, {.x = place.x - canvas.corner.x, .y = place.y - canvas.corner.y}
    );

    if (const auto pixel = surface ? film_.project(surface->point) : std::nullopt)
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

auto PathView::shortened(
    const Vec3& from, const Vec3& to
) const -> Vec3
{
    const auto line = to - from;
    const auto distance = length(line);
    const auto longest = reach_ * 2.5F;
    return distance > longest ? from + (line * (longest / distance)) : to;
}

auto PathView::place(
    const Sight& sight, const Vec3& point
) -> std::optional<ImVec2>
{
    const auto pixel = sight.rays.project(point);

    if (!pixel)
    {
        return std::nullopt;
    }

    return ImVec2{sight.canvas.corner.x + pixel->x, sight.canvas.corner.y + pixel->y};
}

auto PathView::drawLine(
    const Sight& sight, const Vec3& from, const Vec3& to, ImU32 color, float width, bool isDashed
) -> void
{
    const auto a = place(sight, from);
    const auto b = place(sight, to);
    auto pieces = 32;

    if (a && b)
    {
        const auto pixels = std::hypot(b->x - a->x, b->y - a->y);
        pieces = std::clamp(static_cast<int>(pixels / scaled(6)), 2, 160);
    }

    const auto at = [&](int index) -> Vec3 {
        return from + ((to - from) * (static_cast<float>(index) / static_cast<float>(pieces)));
    };

    auto previous = place(sight, from);

    for (auto index = 0; index < pieces; ++index)
    {
        const auto next = place(sight, at(index + 1));
        const auto isGap = isDashed && index % 2 == 1;

        if (previous && next && !isGap)
        {
            const auto middle = (at(index) + at(index + 1)) / 2;
            const auto isHidden = sight.explorer.isHidden(middle, sight.start);
            const auto faded = ImGui::ColorConvertU32ToFloat4(color);
            sight.canvas.list->AddLine(
                *previous,
                *next,
                isHidden ? colorOf(faded, 0.3F) : color,
                isHidden ? std::max(1.0F, width * 0.5F) : width
            );
        }

        previous = next;
    }
}

auto PathView::drawCamera(
    const Sight& sight
) const -> void
{
    auto& list = *sight.canvas.list;
    const auto width = static_cast<float>(picture_.size.width);
    const auto height = static_cast<float>(picture_.size.height);
    const auto line = colorOf(palette::text, 0.75F);

    for (auto y = 0; y < picture_.size.height; ++y)
    {
        for (auto x = 0; x < picture_.size.width; ++x)
        {
            const auto left = static_cast<float>(x);
            const auto top = static_cast<float>(y);
            const auto a = place(sight, filmPoint(left, top));
            const auto b = place(sight, filmPoint(left + 1, top));
            const auto c = place(sight, filmPoint(left + 1, top + 1));
            const auto d = place(sight, filmPoint(left, top + 1));

            if (a && b && c && d)
            {
                const auto& [red, green, blue, _] = picture_[x, y];
                list.AddQuadFilled(*a, *b, *c, *d, IM_COL32(red, green, blue, 225));
            }
        }
    }

    const std::array corners{
        filmPoint(0, 0), filmPoint(width, 0), filmPoint(width, height), filmPoint(0, height)};
    const auto eye = place(sight, film_.origin);

    for (auto index = std::size_t{0}; index < corners.size(); ++index)
    {
        const auto a = place(sight, corners[index]);
        const auto b = place(sight, corners[(index + 1) % corners.size()]);

        if (a && b)
        {
            list.AddLine(*a, *b, line, scaled(1.5F));
        }

        if (a && eye)
        {
            list.AddLine(*eye, *a, colorOf(palette::text, 0.35F), scaled(1));
        }
    }

    if (eye)
    {
        list.AddCircleFilled(*eye, scaled(5), colorOf(palette::text));
        list.AddCircleFilled(*eye, scaled(2.5F), colorOf(palette::ground));
    }

    if (lesson_ == Lesson::FromLamps)
    {
        return;
    }

    const auto left = std::floor(pixel_.x);
    const auto top = std::floor(pixel_.y);
    const auto a = place(sight, filmPoint(left, top));
    const auto b = place(sight, filmPoint(left + 1, top));
    const auto c = place(sight, filmPoint(left + 1, top + 1));
    const auto d = place(sight, filmPoint(left, top + 1));

    if (a && b && c && d)
    {
        list.AddQuad(*a, *b, *c, *d, colorOf(palette::lit), scaled(2));
    }
}

auto PathView::drawStep(
    const Sight& sight, const StoryStep& step, float share, bool isCurrent
) const -> void
{
    auto& list = *sight.canvas.list;
    const auto end = shortened(step.from, step.to);
    const auto tip = step.from + ((end - step.from) * share);
    const auto width = scaled(isCurrent ? 3.5F : 2.5F);

    switch (step.event)
    {
    case StoryEvent::LampSeen:
    case StoryEvent::CameraSeen:
        drawLine(
            sight, step.from, tip, colorOf(palette::lit), scaled(isCurrent ? 2.5F : 1.5F), true
        );
        break;

    case StoryEvent::LampHidden:
    case StoryEvent::CameraHidden:
        drawLine(sight, step.from, tip, colorOf(palette::muted, 0.8F), scaled(1.5F), true);
        break;

    case StoryEvent::Stop:
    case StoryEvent::Emission:
        break;

    default:
        drawLine(sight, step.from, tip, screenColor(visibleColor(step.carried)), width, false);
        break;
    }

    if (const auto front = place(sight, tip); front && isCurrent && share < 1)
    {
        list.AddCircleFilled(*front, scaled(5), colorOf(palette::text));
    }
}

auto PathView::drawFaint(
    const Sight& sight, const PathStory& story
) const -> void
{
    const auto opacity = std::clamp(6 / static_cast<float>(stories_.size() + 4), 0.10F, 0.8F);

    for (const auto& step : story.steps)
    {
        if (step.event == StoryEvent::LampSeen || step.event == StoryEvent::LampHidden ||
            step.event == StoryEvent::CameraHidden)
        {
            continue;
        }

        const auto a = place(sight, step.from);
        const auto b = place(sight, shortened(step.from, step.to));

        if (a && b)
        {
            const auto isSeen = step.event == StoryEvent::CameraSeen;
            sight.canvas.list->AddLine(
                *a,
                *b,
                isSeen ? colorOf(palette::lit, opacity * 0.4F)
                       : screenColor(visibleColor(step.carried), opacity),
                scaled(1.5F)
            );
        }
    }
}

auto PathView::drawPaths(
    Workspace& workspace, const Camera& seenFrom, const Canvas& canvas
) -> void
{
    refresh(workspace);
    animate();
    const auto* const explorer = workspace.explorer();

    if (explorer == nullptr)
    {
        return;
    }

    const ImVec2 end{canvas.corner.x + canvas.size.x, canvas.corner.y + canvas.size.y};
    canvas.list->PushClipRect(canvas.corner, end, true);
    canvas.list->AddRectFilled(canvas.corner, end, colorOf(palette::ground, 0.45F));

    const Sight sight{
        .explorer = *explorer,
        .rays = CameraRays::from(seenFrom, canvas.extent()),
        .start = seenFrom.start(),
        .canvas = canvas,
    };

    drawCamera(sight);

    if (lesson_ != Lesson::OnePath)
    {
        for (const auto& story : stories_)
        {
            drawFaint(sight, story);
        }
    }

    if (lesson_ != Lesson::ManyPaths && !stories_.empty())
    {
        const auto& steps = stories_.front().steps;
        const auto last = std::min(step_, steps.size() - 1);
        auto number = 0;

        for (auto index = std::size_t{0}; index <= last; ++index)
        {
            drawStep(
                sight, steps[index], index == last ? std::min(share_, 1.0F) : 1.0F, index == last
            );
        }

        for (auto index = std::size_t{0}; index <= last; ++index)
        {
            const auto& step = steps[index];
            const auto isBounce = step.event == StoryEvent::Hit || step.event == StoryEvent::Fog ||
                                  step.event == StoryEvent::LampReached;

            if (!isBounce || (index == last && share_ < 1))
            {
                continue;
            }

            ++number;

            if (const auto spot = place(sight, step.to))
            {
                const auto text = std::to_string(number);
                const auto size = ImGui::CalcTextSize(text.c_str());
                canvas.list->AddCircleFilled(*spot, scaled(10), colorOf(palette::ground));
                canvas.list->AddCircle(
                    *spot,
                    scaled(10),
                    index == last ? colorOf(palette::lit) : colorOf(palette::text),
                    0,
                    scaled(1.5F)
                );
                canvas.list->AddText(
                    {spot->x - (size.x / 2), spot->y - (size.y / 2)},
                    colorOf(palette::text),
                    text.c_str()
                );
            }
        }
    }

    canvas.list->PopClipRect();
}

auto PathView::drawSteps(
    Workspace& workspace
) -> void
{
    const auto& steps = stories_.front().steps;
    const auto& names = workspace.source().materialNames;
    const auto rowHeight = (ImGui::GetTextLineHeight() * 2) + scaled(14);
    auto number = 0;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});

    for (auto index = std::size_t{0}; index < steps.size(); ++index)
    {
        const auto& step = steps[index];
        const auto name = step.material ? names[*step.material] : std::string();
        const auto isCurrent = index == step_;
        std::string title;
        std::string detail;
        auto isNumbered = false;

        switch (step.event)
        {
        case StoryEvent::Pixel:
            title = "Leaves the camera";
            detail = "Goes through one pixel";
            break;
        case StoryEvent::Hit:
            title = "Hits " + name;
            detail = turnText(step.turn);
            isNumbered = true;
            break;
        case StoryEvent::Fog:
            title = "Hits a speck of fog";
            detail = turnText(step.turn);
            isNumbered = true;
            break;
        case StoryEvent::LampSeen:
            title = "Looks at a light";
            detail = "Nothing in between, " + lightText(step.added);
            break;
        case StoryEvent::LampHidden:
            title = "Looks at a light";
            detail = "Something hides it, no light";
            break;
        case StoryEvent::LampReached:
            title = "Reaches " + name;
            detail = "Finds " + lightText(step.added);
            isNumbered = true;
            break;
        case StoryEvent::SkyReached:
            title = "Leaves the scene";
            detail = largest(step.added) > 0 ? "Finds " + lightText(step.added) : "No light there";
            break;
        case StoryEvent::Stop:
            title = "Stops";
            detail = "Too little light left to follow";
            break;
        case StoryEvent::Emission:
            title = "Leaves a light";
            detail = "Aims at glass or metal";
            break;
        case StoryEvent::CameraSeen:
            title = "Looks at the camera";
            detail = "Adds light to the pixel in between";
            break;
        case StoryEvent::CameraHidden:
            title = "Looks at the camera";
            detail = "Something hides it";
            break;
        }

        const auto start = ImGui::GetCursorScreenPos();
        const auto width = ImGui::GetContentRegionAvail().x;
        ImGui::PushID(static_cast<int>(index));

        if (ImGui::InvisibleButton("step", {width, rowHeight}))
        {
            step_ = index;
            share_ = 0;
            isPlaying_ = false;
        }

        ImGui::PopID();

        if (isCurrent && std::exchange(shownStep_, step_) != step_)
        {
            ImGui::SetScrollHereY();
        }

        const auto isHovered = ImGui::IsItemHovered();
        auto& canvas = *ImGui::GetWindowDrawList();
        const auto opacity = index <= step_ || isHovered ? 1.0F : 0.45F;

        if (isHovered)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (isCurrent || isHovered)
        {
            canvas.AddRectFilled(
                start,
                {start.x + width, start.y + rowHeight},
                colorOf(isCurrent ? palette::raised : palette::hovered, isCurrent ? 1.0F : 0.5F),
                scaled(4)
            );
        }

        // * the line of the path runs along the list, in the color that the path carries.
        const ImVec2 dot{start.x + scaled(18), start.y + (rowHeight / 2)};

        if (index + 1 < steps.size())
        {
            canvas.AddLine(
                dot,
                {dot.x, dot.y + rowHeight},
                screenColor(visibleColor(steps[index + 1].carried), index < step_ ? 1.0F : 0.3F),
                scaled(3)
            );
        }

        if (index > 0)
        {
            canvas.AddLine(
                {dot.x, start.y},
                dot,
                screenColor(visibleColor(step.carried), index <= step_ ? 1.0F : 0.3F),
                scaled(3)
            );
        }

        if (isNumbered)
        {
            const auto text = std::to_string(++number);
            const auto size = ImGui::CalcTextSize(text.c_str());
            canvas.AddCircleFilled(dot, scaled(10), colorOf(palette::ground));
            canvas.AddCircle(
                dot,
                scaled(10),
                colorOf(isCurrent ? palette::lit : palette::text, opacity),
                0,
                scaled(1.5F)
            );
            canvas.AddText(
                {dot.x - (size.x / 2), dot.y - (size.y / 2)},
                colorOf(palette::text, opacity),
                text.c_str()
            );
        }
        else
        {
            canvas.AddCircleFilled(
                dot,
                scaled(5),
                colorOf(isCurrent ? palette::lit : palette::text, opacity < 1 ? 0.6F : 1.0F)
            );
        }

        const auto textX = start.x + scaled(38);
        canvas.AddText(
            {textX, start.y + scaled(6)}, colorOf(palette::text, opacity), title.c_str()
        );
        canvas.AddText(
            {textX, start.y + scaled(8) + ImGui::GetTextLineHeight()},
            colorOf(palette::muted, opacity),
            detail.c_str()
        );
    }

    ImGui::PopStyleVar();
}

auto PathView::drawAverages() -> void
{
    if (stories_.empty())
    {
        return;
    }

    // * what the pixel would look like after 1, 2, 4 and more paths.
    const auto count = stories_.size();
    std::vector<std::pair<std::size_t, Vec3>> averages;
    Vec3 total;

    for (auto index = std::size_t{0}; index < count; ++index)
    {
        total += stories_[index].color;
        const auto isPower = ((index + 1) & index) == 0;

        if (isPower || index + 1 == count)
        {
            averages.emplace_back(index + 1, total / static_cast<float>(index + 1));
        }
    }

    const auto columns = averages.size() > 6 ? (averages.size() + 1) / 2 : averages.size();
    const auto gap = scaled(8);
    const auto side = std::min(
        scaled(56),
        (ImGui::GetContentRegionAvail().x - (gap * static_cast<float>(columns - 1))) /
            static_cast<float>(columns)
    );

    groupTitle("Average color of the paths");

    for (auto index = std::size_t{0}; index < averages.size(); ++index)
    {
        if (index % columns != 0)
        {
            ImGui::SameLine(0, gap);
        }

        const auto& [paths, color] = averages[index];
        const auto start = ImGui::GetCursorScreenPos();
        const auto text = std::to_string(paths);
        ImGui::Dummy({side, side + ImGui::GetTextLineHeight() + scaled(4)});
        auto& canvas = *ImGui::GetWindowDrawList();
        swatch(canvas, start, side, color);
        canvas.AddText(
            {start.x + ((side - ImGui::CalcTextSize(text.c_str()).x) / 2),
             start.y + side + scaled(3)},
            colorOf(palette::muted),
            text.c_str()
        );
    }

    mutedText("The more paths, the closer the pixel gets to its final color.");
}

auto PathView::drawPage(
    Workspace& workspace
) -> void
{
    static constexpr std::array lessons{"One path", "Many", "From lights"};
    const auto* const explorer = workspace.explorer();
    const auto hasLampPaths = explorer != nullptr && !explorer->scene().causticTargets.empty();
    refresh(workspace);

    pageTitle("Paths of light");
    auto lesson = static_cast<int>(lesson_);

    if (choice("lesson", lessons, lesson))
    {
        lesson_ = static_cast<Lesson>(lesson);
        pathCount_ = lesson_ == Lesson::FromLamps ? 150 : 32;
        step_ = 0;
        share_ = 0;
        isPlaying_ = lesson_ != Lesson::ManyPaths;
        isStale_ = true;
        refresh(workspace);
    }

    ImGui::Dummy({0, scaled(2)});

    if (lesson_ == Lesson::OnePath)
    {
        mutedText(
            "A path follows light backwards, from the camera to the lights. Click a pixel of "
            "the film to choose where it starts."
        );
    }
    else if (lesson_ == Lesson::ManyPaths)
    {
        mutedText(
            "Paths through the same pixel bounce in random directions. The pixel shows "
            "their average."
        );
    }
    else if (hasLampPaths)
    {
        mutedText(
            "Glass and metal gather light in bright spots. Paths that start from the lights "
            "find them."
        );
    }
    else
    {
        mutedText("Nothing here gathers light. Try a scene with glass or smooth metal.");
        return;
    }

    if (lesson_ != Lesson::OnePath)
    {
        ImGui::Dummy({0, scaled(4)});
        const auto most = lesson_ == Lesson::FromLamps ? lampPathsLimit : 256;

        if (slider(
                "Paths",
                pathCount_,
                {.low = 1, .high = static_cast<float>(most), .format = "%d", .isLogarithmic = true}
            ))
        {
            isStale_ = true;
        }
    }

    if (lesson_ != Lesson::ManyPaths && !stories_.empty())
    {
        ImGui::Dummy({0, scaled(2)});

        if (iconButton("back", Icon::Back, "Previous step, Left"))
        {
            isPlaying_ = false;
            step(-1);
        }

        ImGui::SameLine();

        if (iconButton(
                "play", isPlaying_ ? Icon::Pause : Icon::Play, isPlaying_ ? "Pause" : "Play"
            ))
        {
            togglePlay();
        }

        ImGui::SameLine();

        if (iconButton("next", Icon::Next, "Next step, Right"))
        {
            isPlaying_ = false;
            step(1);
        }

        ImGui::SameLine(ImGui::GetContentRegionAvail().x - scaled(36));

        if (iconButton("again", Icon::Again, "Another random path"))
        {
            ++sample_;
            step_ = 0;
            share_ = 0;
            isPlaying_ = true;
            isStale_ = true;
        }
    }
    else if (lesson_ == Lesson::ManyPaths)
    {
        drawAverages();
    }

    if (lesson_ != Lesson::ManyPaths && !stories_.empty())
    {
        if (ImGui::BeginChild("steps", {0, 0}))
        {
            drawSteps(workspace);

            if (lesson_ == Lesson::OnePath)
            {
                const auto& current = stories_.front().steps[step_];
                ImGui::Dummy({0, scaled(8)});
                const auto start = ImGui::GetCursorScreenPos();
                const auto side = scaled(34);
                auto& canvas = *ImGui::GetWindowDrawList();
                ImGui::Dummy({ImGui::GetContentRegionAvail().x, side});
                swatch(canvas, start, side, current.total);
                canvas.AddText(
                    {start.x + side + scaled(10),
                     start.y + ((side - ImGui::GetTextLineHeight()) / 2)},
                    colorOf(palette::text),
                    "Light gathered so far"
                );
                ImGui::Dummy({0, scaled(4)});
                const auto kept = ImGui::GetCursorScreenPos();
                ImGui::Dummy({ImGui::GetContentRegionAvail().x, side});
                swatch(canvas, kept, side, current.carried);
                const auto text =
                    "Light it can still carry, " + percent(luminance(current.carried));
                canvas.AddText(
                    {kept.x + side + scaled(10),
                     kept.y + ((side - ImGui::GetTextLineHeight()) / 2)},
                    colorOf(palette::text),
                    text.c_str()
                );
            }
        }

        ImGui::EndChild();
    }
}

} // namespace raytracer
