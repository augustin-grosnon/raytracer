#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Viewer/BoxTree.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/PathStory.hpp"
#include "raytracer/Viewer/PathView.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto lampPathsLimit = 400;

struct StepText
{
    std::string title;
    std::string detail;
    bool isNumbered = false;
};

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
    return level < 0.005F ? "almost no light" : std::format("+{:.2f} light", level);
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

auto describe(
    const StoryStep& step, const std::string& material, bool isAfterLook
) -> StepText
{
    switch (step.event)
    {
    case StoryEvent::Pixel:
        return {.title = "Leaves the camera", .detail = "Goes through one pixel"};
    case StoryEvent::Hit:
        return {.title = "Hits " + material, .detail = turnText(step.turn), .isNumbered = true};
    case StoryEvent::Fog:
        return {.title = "Hits a speck of fog", .detail = turnText(step.turn), .isNumbered = true};
    case StoryEvent::LampSeen:
        return {
            .title = "Looks at a light", .detail = "Nothing in between, " + lightText(step.added)};
    case StoryEvent::LampHidden:
        return {.title = "Looks at a light", .detail = "Something hides it, no light"};
    case StoryEvent::LampReached:
        return {
            .title = "Reaches " + material,
            .detail =
                isAfterLook ? "Mostly counted by the last look" : "Finds " + lightText(step.added),
            .isNumbered = true};
    case StoryEvent::SkyReached:
        return {
            .title = "Leaves the scene",
            .detail =
                largest(step.added) > 0 ? "Finds " + lightText(step.added) : "No light there"};
    case StoryEvent::Stop:
        return {.title = "Stops", .detail = "Too little light left to follow"};
    case StoryEvent::Emission:
        return {.title = "Leaves a light", .detail = "Aims at glass or metal"};
    case StoryEvent::CameraSeen:
        return {.title = "Looks at the camera", .detail = "Adds light to the pixel in between"};
    case StoryEvent::CameraHidden:
        return {.title = "Looks at the camera", .detail = "Something hides it"};
    }

    return {};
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
        const auto isAfterLook = index > 0 && (steps[index - 1].event == StoryEvent::LampSeen ||
                                               steps[index - 1].event == StoryEvent::LampHidden);
        const auto [title, detail, isNumbered] = describe(step, name, isAfterLook);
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

auto PathView::drawBoxLevels() -> void
{
    const auto rowHeight = (ImGui::GetTextLineHeight() * 2) + scaled(24);
    const auto total = std::max<std::size_t>(boxTree_ ? boxTree_->total() : 0, 1);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});

    if (ImGui::BeginChild("levels", {0, 0}))
    {
        for (auto index = std::size_t{0}; index < boxLevels_.size(); ++index)
        {
            const auto& level = boxLevels_[index];
            const auto isCurrent = index == step_;
            const auto start = ImGui::GetCursorScreenPos();
            const auto width = ImGui::GetContentRegionAvail().x;
            ImGui::PushID(static_cast<int>(index));

            if (ImGui::InvisibleButton("level", {width, rowHeight}))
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
            const auto opacity = index <= step_ || isHovered ? 1.0F : 0.45F;
            auto& canvas = *ImGui::GetWindowDrawList();

            if (isHovered)
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }

            if (isCurrent || isHovered)
            {
                canvas.AddRectFilled(
                    start,
                    {start.x + width, start.y + rowHeight},
                    colorOf(
                        isCurrent ? palette::raised : palette::hovered, isCurrent ? 1.0F : 0.5F
                    ),
                    scaled(4)
                );
            }

            const auto title =
                index == 0 ? std::string("The whole scene")
                           : std::format("Crosses {} of {} boxes", level.entered, level.tested);
            const auto detail = std::format("{} triangles and shapes left", level.left);
            const auto left = start.x + scaled(10);
            const auto right = start.x + width - scaled(10);
            const auto barTop = start.y + rowHeight - scaled(9);
            const auto share = static_cast<float>(level.left) / static_cast<float>(total);
            canvas.AddText(
                {left, start.y + scaled(5)}, colorOf(palette::text, opacity), title.c_str()
            );
            canvas.AddText(
                {left, start.y + scaled(7) + ImGui::GetTextLineHeight()},
                colorOf(palette::muted, opacity),
                detail.c_str()
            );
            canvas.AddRectFilled(
                {left, barTop}, {right, barTop + scaled(3)}, colorOf(palette::line, opacity)
            );
            canvas.AddRectFilled(
                {left, barTop},
                {left + ((right - left) * share), barTop + scaled(3)},
                colorOf(palette::lit, opacity)
            );
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
}

auto PathView::drawAverages() -> void
{
    if (stories_.empty())
    {
        return;
    }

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
    static constexpr std::array lessons{"One path", "Many paths", "From lights", "Boxes"};
    const auto* const explorer = workspace.explorer();
    const auto hasLampPaths = explorer != nullptr && !explorer->scene().causticTargets.empty();
    refresh(workspace);

    pageTitle("Paths of light");
    auto lesson = static_cast<int>(lesson_);

    if (choice("lesson", lessons, lesson, 2))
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
    else if (lesson_ == Lesson::Boxes)
    {
        mutedText(
            "Checking a ray against every triangle would be slow. The scene is sorted into boxes "
            "inside boxes, and a ray only opens those it crosses. Click a pixel of the film to "
            "send another ray."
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

    if (lesson_ == Lesson::ManyPaths || lesson_ == Lesson::FromLamps)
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

    if (stepCount() > 0)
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

        if (lesson_ != Lesson::Boxes)
        {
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
    }
    else if (lesson_ == Lesson::ManyPaths)
    {
        drawAverages();
    }

    if (lesson_ == Lesson::Boxes)
    {
        drawBoxLevels();
    }
    else if (stepCount() > 0)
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
