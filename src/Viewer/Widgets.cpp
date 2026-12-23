#include "raytracer/Viewer/Widgets.hpp"

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Viewer/Theme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <imgui.h>
#include <imgui_internal.h>
#include <numbers>
#include <span>
#include <string_view>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;

auto toScreenCurve(
    float value
) -> float
{
    const auto clamped = std::clamp(value, 0.0F, 1.0F);
    return clamped <= 0.0031308F ? clamped * 12.92F
                                 : (1.055F * std::pow(clamped, 1 / 2.4F)) - 0.055F;
}

auto fromScreenCurve(
    float value
) -> float
{
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

auto addText(
    std::string_view text
) -> void
{
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

auto drawLens(
    ImDrawList& canvas, ImVec2 center, float height, ImU32 color
) -> void
{
    const auto half = height / 2;
    const auto bulge = height * 0.42F;
    canvas.PathLineTo({center.x, center.y - half});
    canvas.PathBezierQuadraticCurveTo({center.x + bulge, center.y}, {center.x, center.y + half});
    canvas.PathBezierQuadraticCurveTo({center.x - bulge, center.y}, {center.x, center.y - half});
    canvas.PathFillConcave(color);
}

auto rowHeight() -> float
{
    return ImGui::GetTextLineHeight() + scaled(22);
}

template <typename Value>
auto sliderOf(
    const char* label, ImGuiDataType type, Value& value, const SliderRange& range
) -> bool
{
    auto& context = *ImGui::GetCurrentContext();
    auto* const window = ImGui::GetCurrentWindow();
    const auto width = ImGui::GetContentRegionAvail().x;
    const auto start = ImGui::GetCursorScreenPos();
    const ImVec2 size{width, rowHeight()};
    const ImRect area(start, start + size);
    const auto id = window->GetID(label);
    ImGui::ItemSize(size);

    if (!ImGui::ItemAdd(area, id, &area, ImGuiItemFlags_Inputable))
    {
        return false;
    }

    const auto low = static_cast<Value>(range.low);
    const auto high = static_cast<Value>(range.high);
    const auto isHovered = ImGui::ItemHoverable(area, id, context.LastItemData.ItemFlags);
    const auto isTyping = ImGui::TempInputIsActive(id);

    if (isTyping || (isHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
    {
        const auto inputTop = start.y + ImGui::GetTextLineHeight() + scaled(2);
        const ImRect field({start.x, inputTop}, {area.Max.x, area.Max.y});
        ImGui::RenderText(start, label);
        return ImGui::TempInputScalar(field, id, label, type, &value, range.format, &low, &high);
    }

    if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left, ImGuiInputFlags_None, id))
    {
        ImGui::SetActiveID(id, window);
        ImGui::SetFocusID(id, window);
        ImGui::FocusWindow(window);
    }

    const auto railY = start.y + ImGui::GetTextLineHeight() + scaled(12);
    const auto inset = scaled(5);
    const ImRect rail(
        {start.x + inset, railY - scaled(8)}, {area.Max.x - inset, railY + scaled(8)}
    );
    const auto flags = range.isLogarithmic ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None;
    ImRect grab;
    const auto isChanged =
        ImGui::SliderBehavior(rail, id, type, &value, &low, &high, range.format, flags, &grab);

    if (isChanged)
    {
        ImGui::MarkItemEdited(id);
    }

    const auto isBright = isHovered || context.ActiveId == id;
    auto& canvas = *window->DrawList;
    const auto thickness = std::max(1.0F, std::round(scaled(2)));
    const auto beadX = std::clamp(grab.GetCenter().x, rail.Min.x, rail.Max.x);
    const auto snapped = std::round(railY);

    canvas.AddRectFilled(
        {start.x, snapped}, {area.Max.x, snapped + thickness}, colorOf(palette::line)
    );
    canvas.AddRectFilled({start.x, snapped}, {beadX, snapped + thickness}, colorOf(palette::lit));
    drawLens(
        canvas,
        {beadX, snapped + (thickness / 2)},
        scaled(isBright ? 20 : 17),
        colorOf(isBright ? palette::lit : palette::text)
    );

    std::array<char, 64> text{};
    const auto* const end =
        text.data() + ImGui::DataTypeFormatString(
                          text.data(), static_cast<int>(text.size()), type, &value, range.format
                      );
    ImGui::RenderText(start, label);
    ImGui::PushStyleColor(ImGuiCol_Text, isBright ? palette::text : palette::muted);
    ImGui::RenderText(
        {area.Max.x - ImGui::CalcTextSize(text.data(), end).x, start.y}, text.data(), end
    );
    ImGui::PopStyleColor();

    if (isHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }

    return isChanged;
}

} // namespace

auto screenColor(
    const Vec3& color, float opacity
) -> ImU32
{
    return ImGui::ColorConvertFloat4ToU32(
        {toScreenCurve(color.x), toScreenCurve(color.y), toScreenCurve(color.z), opacity}
    );
}

auto drawIcon(
    ImDrawList& canvas, Icon icon, ImVec2 center, float size, ImU32 color
) -> void
{
    const auto unit = size / 20;
    const auto line = std::max(1.0F, 1.5F * unit);
    const auto at = [&](float x, float y) -> ImVec2 {
        return {center.x + (x * unit), center.y + (y * unit)};
    };

    switch (icon)
    {
    case Icon::Scenes:
        for (const auto& [x, y] : {ImVec2{-8, -7}, ImVec2{1, -7}, ImVec2{-8, 1}, ImVec2{1, 1}})
        {
            canvas.AddRect(at(x, y), at(x + 7, y + 6), color, unit, 0, line);
        }
        break;

    case Icon::Camera:
        canvas.AddRect(at(-9, -5), at(9, 7), color, 2 * unit, 0, line);
        canvas.AddLine(at(-4, -5), at(-2, -8), color, line);
        canvas.AddLine(at(-2, -8), at(2, -8), color, line);
        canvas.AddLine(at(2, -8), at(4, -5), color, line);
        canvas.AddCircle(at(0, 1), 3.5F * unit, color, 0, line);
        break;

    case Icon::Light:
        canvas.AddCircle(at(0, 0), 3.5F * unit, color, 0, line);

        for (auto ray = 0; ray < 8; ++ray)
        {
            const auto angle = static_cast<float>(ray) * pi / 4;
            const auto x = std::cos(angle);
            const auto y = std::sin(angle);
            canvas.AddLine(at(x * 6, y * 6), at(x * 9, y * 9), color, line);
        }
        break;

    case Icon::Material:
        canvas.AddCircle(at(0, 0), 8 * unit, color, 0, line);
        canvas.PathArcTo(at(0, 0), 5 * unit, pi * 1.05F, pi * 1.45F);
        canvas.PathStroke(color, 0, line);
        canvas.PathArcTo(at(0, 0), 8 * unit, 0, pi * 0.62F);
        canvas.PathArcTo(at(-3, -3), 9.2F * unit, pi * 0.50F, pi * 0.08F);
        canvas.PathFillConcave(color);
        break;

    case Icon::Render:
        canvas.AddRect(at(-9, -7), at(9, 7), color, unit, 0, line);
        canvas.AddCircle(at(-4, -2), 1.8F * unit, color, 0, line);
        canvas.AddLine(at(-9, 6), at(-1, 1), color, line);
        canvas.AddLine(at(-1, 1), at(3, 4), color, line);
        canvas.AddLine(at(3, 4), at(6, 1), color, line);
        canvas.AddLine(at(6, 1), at(9, 4), color, line);
        break;

    case Icon::Paths:
        canvas.AddLine(at(-8, -6), at(-1, 6), color, line);
        canvas.AddLine(at(-1, 6), at(4, -3), color, line);
        canvas.AddLine(at(4, -3), at(9, 3), color, line);
        canvas.AddCircleFilled(at(-8, -6), 2.2F * unit, color);
        canvas.AddCircleFilled(at(-1, 6), 2.2F * unit, color);
        canvas.AddCircleFilled(at(4, -3), 2.2F * unit, color);
        break;

    case Icon::Keys:
        canvas.AddRect(at(-9, -6), at(9, 6), color, 1.5F * unit, 0, line);

        for (const auto x : {-5.5F, -1.8F, 1.8F, 5.5F})
        {
            canvas.AddRectFilled(at(x - 0.9F, -3), at(x + 0.9F, -1.2F), color);
        }

        canvas.AddRectFilled(at(-5, 1.6F), at(5, 3.4F), color);
        break;

    case Icon::Back:
        canvas.AddTriangleFilled(at(5, -7), at(5, 7), at(-5, 0), color);
        canvas.AddRectFilled(at(-7, -7), at(-5, 7), color);
        break;

    case Icon::Next:
        canvas.AddTriangleFilled(at(-5, -7), at(5, 0), at(-5, 7), color);
        canvas.AddRectFilled(at(5, -7), at(7, 7), color);
        break;

    case Icon::Play:
        canvas.AddTriangleFilled(at(-5, -8), at(8, 0), at(-5, 8), color);
        break;

    case Icon::Pause:
        canvas.AddRectFilled(at(-6, -7), at(-2, 7), color);
        canvas.AddRectFilled(at(2, -7), at(6, 7), color);
        break;

    case Icon::Again:
        canvas.PathArcTo(at(0, 0), 7 * unit, -pi * 0.25F, pi * 1.35F);
        canvas.PathStroke(color, 0, line);
        canvas.AddTriangleFilled(at(1, -9), at(8, -7), at(3, -2), color);
        break;

    case Icon::Save:
        canvas.AddLine(at(0, -8), at(0, 2), color, line);
        canvas.AddLine(at(-4, -2), at(0, 2), color, line);
        canvas.AddLine(at(4, -2), at(0, 2), color, line);
        canvas.AddLine(at(-8, 3), at(-8, 8), color, line);
        canvas.AddLine(at(-8, 8), at(8, 8), color, line);
        canvas.AddLine(at(8, 8), at(8, 3), color, line);
        break;

    case Icon::Undo:
        canvas.PathArcTo(at(0, 2), 6 * unit, -pi * 0.85F, pi * 0.35F);
        canvas.PathStroke(color, 0, line);
        canvas.AddTriangleFilled(at(-9, -5), at(-2, -4), at(-7, 2), color);
        break;

    case Icon::Redo:
        canvas.PathArcTo(at(0, 2), 6 * unit, pi * 0.65F, pi * 1.85F);
        canvas.PathStroke(color, 0, line);
        canvas.AddTriangleFilled(at(9, -5), at(2, -4), at(7, 2), color);
        break;

    case Icon::Sphere:
        canvas.AddCircle(at(0, 0), 8 * unit, color, 0, line);
        canvas.AddEllipse(at(0, 0), {8 * unit, 2.6F * unit}, color, 0, 0, line);
        break;

    case Icon::Box:
        canvas.AddQuad(at(0, -9), at(8, -5), at(0, -1), at(-8, -5), color, line);
        canvas.AddLine(at(-8, -5), at(-8, 5), color, line);
        canvas.AddLine(at(8, -5), at(8, 5), color, line);
        canvas.AddLine(at(0, -1), at(0, 9), color, line);
        canvas.AddLine(at(-8, 5), at(0, 9), color, line);
        canvas.AddLine(at(8, 5), at(0, 9), color, line);
        break;

    case Icon::Cylinder:
        canvas.AddEllipse(at(0, -6), {6 * unit, 2.4F * unit}, color, 0, 0, line);
        canvas.AddLine(at(-6, -6), at(-6, 6), color, line);
        canvas.AddLine(at(6, -6), at(6, 6), color, line);
        canvas.PathEllipticalArcTo(at(0, 6), {6 * unit, 2.4F * unit}, 0, 0, pi);
        canvas.PathStroke(color, 0, line);
        break;

    case Icon::Cone:
        canvas.AddLine(at(0, -9), at(-7, 6), color, line);
        canvas.AddLine(at(0, -9), at(7, 6), color, line);
        canvas.PathEllipticalArcTo(at(0, 6), {7 * unit, 2.6F * unit}, 0, 0, pi);
        canvas.PathStroke(color, 0, line);
        break;

    case Icon::Torus:
        canvas.AddEllipse(at(0, 0), {9 * unit, 6 * unit}, color, 0, 0, line);
        canvas.AddEllipse(at(0, -0.5F), {4 * unit, 1.8F * unit}, color, 0, 0, line);
        break;

    case Icon::Menger:
        canvas.AddRect(at(-8, -8), at(8, 8), color, 0, 0, line);
        canvas.AddRectFilled(at(-2.5F, -2.5F), at(2.5F, 2.5F), color);

        for (const auto x : {-5.3F, 0.0F, 5.3F})
        {
            for (const auto y : {-5.3F, 0.0F, 5.3F})
            {
                canvas.AddRectFilled(at(x - 0.9F, y - 0.9F), at(x + 0.9F, y + 0.9F), color);
            }
        }

        break;

    case Icon::Sierpinski:
        canvas.AddTriangleFilled(at(0, -8), at(4.5F, 0), at(-4.5F, 0), color);
        canvas.AddTriangleFilled(at(-4.5F, 0), at(0, 8), at(-9, 8), color);
        canvas.AddTriangleFilled(at(4.5F, 0), at(9, 8), at(0, 8), color);
        break;

    case Icon::Tanglecube:
        canvas.PathLineTo(at(-6, -8));
        canvas.PathBezierQuadraticCurveTo(at(0, -3), at(6, -8));
        canvas.PathBezierQuadraticCurveTo(at(10, -10), at(8, -6));
        canvas.PathBezierQuadraticCurveTo(at(3, 0), at(8, 6));
        canvas.PathBezierQuadraticCurveTo(at(10, 10), at(6, 8));
        canvas.PathBezierQuadraticCurveTo(at(0, 3), at(-6, 8));
        canvas.PathBezierQuadraticCurveTo(at(-10, 10), at(-8, 6));
        canvas.PathBezierQuadraticCurveTo(at(-3, 0), at(-8, -6));
        canvas.PathBezierQuadraticCurveTo(at(-10, -10), at(-6, -8));
        canvas.PathStroke(color, ImDrawFlags_Closed, line);
        canvas.AddCircle(at(0, 0), 2 * unit, color, 0, line);
        break;

    case Icon::Moebius:
        canvas.AddBezierCubic(at(-9, -3), at(-6, -9), at(6, -9), at(9, -3), color, line);
        canvas.AddBezierCubic(at(-9, 3), at(-5, -3), at(5, -3), at(9, 3), color, line);
        canvas.AddLine(at(-9, -3), at(-9, 3), color, line);
        canvas.AddLine(at(9, -3), at(9, 3), color, line);
        canvas.AddBezierCubic(at(-9, 3), at(-5, 9), at(3, 8), at(9, -3), color, line);
        canvas.AddBezierCubic(at(-9, -3), at(-4, 3), at(4, 9), at(9, 3), color, line);
        break;

    case Icon::Waves:
        for (const auto y : {-5.0F, 0.0F, 5.0F})
        {
            canvas.AddBezierCubic(at(-9, y), at(-5, y - 6), at(-4, y + 6), at(0, y), color, line);
            canvas.AddBezierCubic(at(0, y), at(4, y - 6), at(5, y + 6), at(9, y), color, line);
        }

        break;

    case Icon::Lamp:
        canvas.PathArcTo(at(0, -2), 6 * unit, pi * 0.7F, pi * 2.3F);
        canvas.PathStroke(color, 0, line);
        canvas.AddLine(at(-3.5F, 3), at(-3, 6), color, line);
        canvas.AddLine(at(3.5F, 3), at(3, 6), color, line);
        canvas.AddLine(at(-3, 6), at(3, 6), color, line);
        canvas.AddLine(at(-2, 9), at(2, 9), color, line);
        break;
    }
}

auto pageTitle(
    std::string_view text
) -> void
{
    ImGui::PushFont(headingFont(), 22);
    addText(text);
    ImGui::PopFont();
    ImGui::Dummy({0, scaled(4)});
}

auto groupTitle(
    std::string_view text
) -> void
{
    const auto isFirst = ImGui::GetCursorPosY() < scaled(56);
    ImGui::Dummy({0, scaled(isFirst ? 0.0F : 10.0F)});
    ImGui::PushFont(headingFont(), 15);
    addText(text);
    ImGui::PopFont();
}

auto mutedText(
    std::string_view text
) -> void
{
    ImGui::PushStyleColor(ImGuiCol_Text, palette::muted);
    ImGui::PushTextWrapPos(0);
    addText(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

auto tooltip(
    std::string_view text
) -> void
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::BeginTooltip();
        addText(text);
        ImGui::EndTooltip();
    }
}

auto slider(
    const char* label, float& value, const SliderRange& range
) -> bool
{
    return sliderOf(label, ImGuiDataType_Float, value, range);
}

auto slider(
    const char* label, int& value, const SliderRange& range
) -> bool
{
    return sliderOf(label, ImGuiDataType_S32, value, range);
}

auto toggle(
    const char* label, bool& value
) -> bool
{
    const auto start = ImGui::GetCursorScreenPos();
    const auto width = ImGui::GetContentRegionAvail().x;
    const auto height = ImGui::GetTextLineHeight() + scaled(10);
    const auto isPressed = ImGui::InvisibleButton(label, {width, height});
    const auto isHovered = ImGui::IsItemHovered();
    auto& canvas = *ImGui::GetWindowDrawList();

    if (isPressed)
    {
        value = !value;
    }

    if (isHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    canvas.AddText({start.x, start.y + scaled(5)}, colorOf(palette::text), label);

    const auto trackWidth = scaled(32);
    const auto trackHeight = scaled(18);
    const auto right = start.x + width;
    const auto middle = start.y + (height / 2);
    const auto radius = trackHeight / 2;
    const auto off = isHovered ? palette::hovered : palette::raised;
    const auto track = value ? palette::lit : off;
    const auto knobX = value ? right - radius : right - trackWidth + radius;
    canvas.AddRectFilled(
        {right - trackWidth, middle - radius}, {right, middle + radius}, colorOf(track), radius
    );
    canvas.AddCircleFilled(
        {knobX, middle},
        radius - scaled(isHovered ? 2.0F : 3.0F),
        colorOf(value ? palette::onLit : palette::muted)
    );
    return isPressed;
}

auto choice(
    const char* id, std::span<const char* const> names, int& index, int columns
) -> bool
{
    const auto count = static_cast<int>(names.size());
    const auto perRow = columns > 0 ? columns : count;
    const auto gap = scaled(4);
    const auto width = (ImGui::GetContentRegionAvail().x - (gap * static_cast<float>(perRow - 1))) /
                       static_cast<float>(perRow);
    auto isChanged = false;

    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {scaled(2), ImGui::GetStyle().FramePadding.y});

    for (auto position = 0; position < count; ++position)
    {
        const auto isChosen = position == index;

        if (position % perRow != 0)
        {
            ImGui::SameLine();
        }

        if (isChosen)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, palette::lit);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, palette::lit);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, palette::lit);
            ImGui::PushStyleColor(ImGuiCol_Text, palette::onLit);
        }

        if (ImGui::Button(names[static_cast<std::size_t>(position)], {width, 0}) && !isChosen)
        {
            index = position;
            isChanged = true;
        }

        if (isChosen)
        {
            ImGui::PopStyleColor(4);
        }

        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
    }

    ImGui::PopStyleVar(2);
    ImGui::PopID();
    ImGui::Dummy({0, scaled(2)});
    return isChanged;
}

auto colorField(
    const char* label, Vec3& color
) -> bool
{
    ImGui::PushID(label);
    const auto start = ImGui::GetCursorScreenPos();
    const auto width = ImGui::GetContentRegionAvail().x;
    const auto height = ImGui::GetTextLineHeight() + scaled(12);
    const ImVec2 swatch{scaled(64), height - scaled(2)};

    if (ImGui::InvisibleButton("swatch", {width, height}))
    {
        ImGui::OpenPopup("picker");
    }

    const auto isHovered = ImGui::IsItemHovered();

    if (isHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    auto& canvas = *ImGui::GetWindowDrawList();
    const ImVec2 corner{start.x + width - swatch.x, start.y + scaled(1)};
    const ImVec2 end{corner.x + swatch.x, corner.y + swatch.y};
    canvas.AddText({start.x, start.y + scaled(6)}, colorOf(palette::text), label);
    canvas.AddRectFilled(corner, end, screenColor(color), scaled(3));
    canvas.AddRect(corner, end, colorOf(isHovered ? palette::text : palette::line), scaled(3));

    auto isChanged = false;

    if (ImGui::BeginPopup("picker"))
    {
        std::array values{toScreenCurve(color.x), toScreenCurve(color.y), toScreenCurve(color.z)};
        ImGui::SetNextItemWidth(scaled(220));

        if (ImGui::ColorPicker3(
                "##color",
                values.data(),
                ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoLabel |
                    ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex
            ))
        {
            color = {
                fromScreenCurve(values[0]), fromScreenCurve(values[1]), fromScreenCurve(values[2])};
            isChanged = true;
        }

        ImGui::EndPopup();
    }

    ImGui::PopID();
    return isChanged;
}

auto button(
    const char* label, float width
) -> bool
{
    const auto isPressed = ImGui::Button(label, {width, 0});

    if (ImGui::IsItemHovered())
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    return isPressed;
}

auto iconButton(
    const char* id, Icon icon, const char* hint, bool isOn
) -> bool
{
    const auto side = scaled(36);
    const auto start = ImGui::GetCursorScreenPos();
    const auto isPressed = ImGui::InvisibleButton(id, {side, side});
    const auto isHovered = ImGui::IsItemHovered();
    auto& canvas = *ImGui::GetWindowDrawList();

    if (isOn || isHovered)
    {
        canvas.AddRectFilled(
            start,
            {start.x + side, start.y + side},
            colorOf(isOn ? palette::lit : palette::hovered),
            scaled(4)
        );
    }

    if (isHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    const auto opacity = ImGui::GetStyle().Alpha;
    drawIcon(
        canvas,
        icon,
        {start.x + (side / 2), start.y + (side / 2)},
        scaled(20),
        colorOf(isOn ? palette::onLit : palette::text, opacity)
    );
    tooltip(hint);
    return isPressed;
}

} // namespace raytracer
