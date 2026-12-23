#include "raytracer/Viewer/Theme.hpp"

#include "raytracer/Viewer/Fonts.hpp"

#include <imgui.h>
#include <span>

namespace raytracer
{

namespace
{

constexpr auto textSize = 15.0F;

auto addFont(
    std::span<const unsigned char> data
) -> ImFont*
{
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;

    // ! Dear ImGui takes a pointer to mutable data, and does not write to it.
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(data.data()), // NOLINT(cppcoreguidelines-pro-type-const-cast)
        static_cast<int>(data.size()),
        0,
        &config
    );
}

} // namespace

auto colorOf(
    const ImVec4& color, float opacity
) -> ImU32
{
    return ImGui::ColorConvertFloat4ToU32({color.x, color.y, color.z, color.w * opacity});
}

auto applyTheme(
    float scale
) -> void
{
    addFont(regularFont());
    addFont(semiBoldFont());

    auto& style = ImGui::GetStyle();
    style = {};
    style.FontSizeBase = textSize;
    style.WindowPadding = {16, 14};
    style.WindowBorderSize = 0;
    style.WindowRounding = 0;
    style.ChildBorderSize = 0;
    style.PopupRounding = 4;
    style.PopupBorderSize = 1;
    style.FrameRounding = 3;
    style.FramePadding = {10, 6};
    style.ItemSpacing = {8, 8};
    style.ScrollbarSize = 9;
    style.ScrollbarRounding = 4;
    style.GrabRounding = 3;
    style.DisabledAlpha = 0.45F;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;

    const std::span colors(style.Colors);
    colors[ImGuiCol_Text] = palette::text;
    colors[ImGuiCol_TextDisabled] = palette::muted;
    colors[ImGuiCol_WindowBg] = palette::panel;
    colors[ImGuiCol_ChildBg] = {0, 0, 0, 0};
    colors[ImGuiCol_PopupBg] = palette::panel;
    colors[ImGuiCol_Border] = palette::line;
    colors[ImGuiCol_FrameBg] = palette::raised;
    colors[ImGuiCol_FrameBgHovered] = palette::hovered;
    colors[ImGuiCol_FrameBgActive] = palette::hovered;
    colors[ImGuiCol_Button] = palette::raised;
    colors[ImGuiCol_ButtonHovered] = palette::hovered;
    colors[ImGuiCol_ButtonActive] = palette::line;
    colors[ImGuiCol_Header] = palette::raised;
    colors[ImGuiCol_HeaderHovered] = palette::hovered;
    colors[ImGuiCol_HeaderActive] = palette::line;
    colors[ImGuiCol_Separator] = palette::line;
    colors[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
    colors[ImGuiCol_ScrollbarGrab] = palette::raised;
    colors[ImGuiCol_ScrollbarGrabHovered] = palette::hovered;
    colors[ImGuiCol_ScrollbarGrabActive] = palette::line;
    colors[ImGuiCol_TextSelectedBg] = {palette::lit.x, palette::lit.y, palette::lit.z, 0.35F};
    colors[ImGuiCol_InputTextCursor] = palette::lit;
}

auto scaled(
    float length
) -> float
{
    return length * ImGui::GetStyle().FontScaleDpi;
}

auto headingFont() -> ImFont*
{
    return ImGui::GetIO().Fonts->Fonts[1];
}

} // namespace raytracer
