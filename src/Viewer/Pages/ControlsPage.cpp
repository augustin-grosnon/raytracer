#include "raytracer/Viewer/KeyMap.hpp"
#include "raytracer/Viewer/Keyboard.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"

#include <array>
#include <imgui.h>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace raytracer
{

namespace
{

using Row = std::pair<Action, const char*>;

constexpr std::array cameraRows{
    Row{Action::Forward, "Forward"},
    Row{Action::Backward, "Backward"},
    Row{Action::Left, "Left"},
    Row{Action::Right, "Right"},
    Row{Action::Up, "Up"},
    Row{Action::Down, "Down"},
    Row{Action::Faster, "4 times faster"},
    Row{Action::ResetCamera, "Back to the start"},
};

constexpr std::array windowRows{
    Row{Action::Previous, "Previous scene or step"},
    Row{Action::Next, "Next scene or step"},
    Row{Action::HidePanel, "Hide the panel"},
    Row{Action::SaveImage, "Save the image"},
};

constexpr std::array objectRows{
    Row{Action::Undo, "Undo, with Shift to redo"},
    Row{Action::Duplicate, "Duplicate"},
    Row{Action::Delete, "Delete"},
};

auto drawMouse() -> void
{
    static constexpr std::array controls{
        std::pair{"Look around", "Drag"},
        std::pair{"Turn around the target", "Right drag"},
        std::pair{"Closer, farther", "Wheel"},
        std::pair{"Lift an object", "Shift drag"},
    };

    groupTitle("Mouse");

    for (const auto& [action, input] : controls)
    {
        const auto right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        mutedText(action);
        ImGui::SameLine(right - ImGui::CalcTextSize(input).x);
        ImGui::TextUnformatted(input);
    }
}

} // namespace

auto ControlsPage::isWaiting() const -> bool
{
    return waiting_.has_value();
}

auto ControlsPage::stopWaiting() -> void
{
    waiting_.reset();
}

auto ControlsPage::take(
    KeyMap& keys, int key
) -> void
{
    if (const auto action = std::exchange(waiting_, std::nullopt))
    {
        keys.bind(*action, key);
        hasFailed_ = !saveKeys(keys);
    }
}

auto ControlsPage::draw(
    KeyMap& keys
) -> void
{
    const auto drawRows = [&](const char* title, std::span<const Row> rows) -> void {
        groupTitle(title);

        for (const auto& [action, name] : rows)
        {
            const auto isWaiting = waiting_ == action;
            const auto text = isWaiting ? std::string("Press a key") : keysOf(keys, action);
            const auto width = scaled(104);
            const auto right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
            ImGui::PushID(name);
            ImGui::AlignTextToFramePadding();
            mutedText(name);
            ImGui::SameLine(right - width);

            if (isWaiting)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, palette::lit);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, palette::lit);
                ImGui::PushStyleColor(ImGuiCol_Text, palette::onLit);
            }

            if (button((text + "###key").c_str(), width))
            {
                waiting_ = isWaiting ? std::nullopt : std::optional(action);
            }

            if (isWaiting)
            {
                ImGui::PopStyleColor(3);
            }

            ImGui::PopID();
        }
    };

    pageTitle("Controls");
    drawRows("Camera", cameraRows);
    drawRows("Window", windowRows);
    drawRows("Objects", objectRows);
    ImGui::Dummy({0, scaled(4)});

    const auto usual = usualKeys();
    ImGui::BeginDisabled(keys == usual);

    if (button("Default keys", -1))
    {
        keys = usual;
        waiting_.reset();
        hasFailed_ = !saveKeys(keys);
    }

    ImGui::EndDisabled();

    if (hasFailed_)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::danger);
        ImGui::TextUnformatted("The keys could not be saved");
        ImGui::PopStyleColor();
    }

    drawMouse();
}

} // namespace raytracer
