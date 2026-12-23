#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Viewer/BoxTree.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/PathStory.hpp"
#include "raytracer/Viewer/PathView.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <imgui.h>
#include <optional>
#include <string>
#include <vector>

namespace raytracer
{

auto PathView::visibleColor(
    const Vec3& carried
) -> Vec3
{
    const auto brightest = largest(carried);
    return brightest > 0 ? (carried / brightest * 0.9F) + Vec3{0.06F} : Vec3{0.35F};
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

auto PathView::drawBoxes(
    const Sight& sight
) const -> void
{
    if (boxLevels_.empty())
    {
        return;
    }

    const auto outline = [&](const Bounds& box, ImU32 color, float width) -> void {
        const auto corner = [&](std::size_t index) -> std::optional<ImVec2> {
            return place(
                sight,
                {(index & 1U) != 0 ? box.upper.x : box.lower.x,
                 (index & 2U) != 0 ? box.upper.y : box.lower.y,
                 (index & 4U) != 0 ? box.upper.z : box.lower.z}
            );
        };

        for (auto index = std::size_t{0}; index < 8; ++index)
        {
            for (const auto side : {1U, 2U, 4U})
            {
                const auto from = corner(index);
                const auto to = corner(index | side);

                if ((index & side) == 0 && from && to)
                {
                    sight.canvas.list->AddLine(*from, *to, color, width);
                }
            }
        }
    };

    const auto& level = boxLevels_[std::min(step_, boxLevels_.size() - 1)];
    const auto shown = std::min(share_, 1.0F);

    for (const auto& box : level.skipped)
    {
        outline(box, colorOf(palette::muted, 0.45F * shown), scaled(1));
    }

    for (const auto& box : level.crossed)
    {
        outline(box, colorOf(palette::lit, 0.3F + (0.7F * shown)), scaled(2));
    }

    drawLine(sight, film_.origin, boxRayEnd_, colorOf(palette::text), scaled(2.5F), false);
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

    if (lesson_ == Lesson::Boxes)
    {
        drawBoxes(sight);
    }

    if (lesson_ != Lesson::OnePath)
    {
        for (const auto& story : stories_)
        {
            drawFaint(sight, story);
        }
    }

    if (!stories_.empty() && stepCount() > 0)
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

} // namespace raytracer
