#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Thumbnails.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Window.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <imgui.h>
#include <string>
#include <string_view>

namespace raytracer
{

namespace
{

auto readable(
    std::string name
) -> std::string
{
    std::ranges::replace(name, '-', ' ');
    std::ranges::replace(name, '_', ' ');

    if (!name.empty())
    {
        name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
    }

    return name;
}

auto contains(
    std::string_view text, std::string_view part
) -> bool
{
    const auto lower = [](char letter) -> int {
        return std::tolower(static_cast<unsigned char>(letter));
    };
    return !std::ranges::search(text, part, {}, lower, lower).empty() || part.empty();
}

auto sceneCard(
    const std::string& name, const Texture2D* picture, bool isOpen, float width
) -> bool
{
    const auto height = width * Thumbnails::size.height / Thumbnails::size.width;
    const auto start = ImGui::GetCursorScreenPos();
    const auto textHeight = ImGui::GetTextLineHeight();
    const auto isPressed =
        ImGui::InvisibleButton("scene", {width, height + textHeight + scaled(8)});
    const auto isHovered = ImGui::IsItemHovered();

    if (!ImGui::IsItemVisible())
    {
        return isPressed;
    }

    auto& canvas = *ImGui::GetWindowDrawList();
    const ImVec2 end{start.x + width, start.y + height};

    if (picture != nullptr && picture->id() != 0)
    {
        canvas.AddImageRounded(
            static_cast<ImTextureID>(picture->id()),
            start,
            end,
            {0, 0},
            {1, 1},
            IM_COL32_WHITE,
            scaled(3)
        );
    }
    else
    {
        canvas.AddRectFilled(start, end, colorOf(palette::raised), scaled(3));
    }

    if (isOpen || isHovered)
    {
        const auto line = scaled(2);
        canvas.AddRect(
            {start.x - line, start.y - line},
            {end.x + line, end.y + line},
            colorOf(isOpen ? palette::lit : palette::text),
            scaled(4),
            0,
            line
        );
    }

    if (isHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    const ImVec4 clip{start.x, start.y, end.x, end.y + textHeight + scaled(8)};
    canvas.AddText(
        nullptr,
        0,
        {start.x, end.y + scaled(4)},
        colorOf(isOpen || isHovered ? palette::text : palette::muted),
        name.c_str(),
        nullptr,
        0,
        &clip
    );

    if (isHovered && ImGui::CalcTextSize(name.c_str()).x > width)
    {
        tooltip(name);
    }

    return isPressed;
}

} // namespace

auto ScenesPage::thumbnails() -> Thumbnails&
{
    return thumbnails_;
}

auto ScenesPage::draw(
    Workspace& workspace
) -> void
{
    pageTitle("Scenes");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##search", "Search", search_.data(), search_.size());

    if (!ImGui::BeginChild("list"))
    {
        ImGui::EndChild();
        return;
    }

    const std::string_view search = search_.data();
    const auto gap = scaled(12);
    const auto margin = scaled(3);
    const auto width = (ImGui::GetContentRegionAvail().x - gap - (2 * margin)) / 2;
    const auto& files = workspace.files();
    auto opened = files.size();
    auto isEmpty = true;
    std::filesystem::path folder;
    auto column = 0;

    for (auto index = std::size_t{0}; index < files.size(); ++index)
    {
        const auto& file = files[index];
        const auto name = readable(file.stem().string());
        const auto group = readable(file.parent_path().filename().string());

        if (!contains(name, search) && !contains(group, search))
        {
            continue;
        }

        if (isEmpty || file.parent_path() != folder)
        {
            folder = file.parent_path();
            column = 0;

            if (!group.empty())
            {
                groupTitle(group);
                ImGui::Dummy({0, scaled(2)});
            }
        }

        isEmpty = false;

        if (column == 0)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + margin);
        }
        else
        {
            ImGui::SameLine(0, gap);
        }

        const auto isOpen = index == workspace.current();
        const auto top = ImGui::GetCursorScreenPos().y;
        const auto isNear = top < ImGui::GetWindowPos().y + (ImGui::GetWindowHeight() * 1.5F) &&
                            top > ImGui::GetWindowPos().y - (ImGui::GetWindowHeight() * 0.5F);
        const auto* const picture = isNear ? thumbnails_.find(file) : nullptr;

        ImGui::PushID(static_cast<int>(index));

        if (sceneCard(name, picture, isOpen, width))
        {
            opened = index;
        }

        ImGui::PopID();

        if (isOpen && shownFile_ != workspace.fileNumber())
        {
            shownFile_ = workspace.fileNumber();
            ImGui::SetScrollHereY();
        }

        column = 1 - column;
    }

    if (isEmpty)
    {
        mutedText("No scene has this name");
    }

    ImGui::EndChild();

    if (opened != files.size())
    {
        workspace.open(opened);
        shownFile_ = workspace.fileNumber();
    }
}

} // namespace raytracer
