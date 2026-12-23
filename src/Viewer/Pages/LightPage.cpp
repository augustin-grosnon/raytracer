#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Sky.hpp"
#include "raytracer/Scene/Texture.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <array>
#include <cstdint>
#include <imgui.h>
#include <span>
#include <utility>

namespace raytracer
{

namespace
{

constexpr SliderRange brightnessRange{
    .low = 0, .high = 20, .format = "%.2f", .isLogarithmic = true};

enum class Surroundings : std::uint8_t
{
    Plain,
    OpenSky,
    Photo
};

auto drawBrightness(
    Vec3& color, bool hasColor
) -> bool
{
    auto brightness = largest(color);
    auto hue = brightness > 0 ? color / brightness : Vec3{1};
    auto isChanged = hasColor && colorField("Color", hue);
    isChanged |= slider("Brightness", brightness, brightnessRange);

    if (isChanged)
    {
        color = hue * brightness;
    }

    return isChanged;
}

auto drawSurroundings(
    Workspace& workspace
) -> void
{
    static constexpr std::array names{"Color", "Sky", "Photo"};
    auto& environment = workspace.scene().environment;
    auto& source = workspace.source();
    const auto& first = workspace.firstEnvironment();
    const auto hasPhoto = !source.environmentImage.empty();
    const auto shown = environment.image ? Surroundings::Photo : Surroundings::Plain;
    auto index = static_cast<int>(source.sky ? Surroundings::OpenSky : shown);

    groupTitle("Surroundings");

    if (choice("surroundings", std::span(names).first(hasPhoto ? 3 : 2), index))
    {
        const auto kind = static_cast<Surroundings>(index);
        const auto rotation = environment.rotation;
        source.sky.reset();

        if (kind == Surroundings::OpenSky)
        {
            source.sky = Sky{};
            environment.color = Vec3{1};
            workspace.applySky();
            return;
        }

        environment =
            kind == Surroundings::Photo ? first : Environment{.color = {0.5F, 0.55F, 0.6F}};
        environment.rotation = rotation;
        workspace.applyScene();
    }

    auto isChanged = false;

    if (source.sky)
    {
        auto isMoved =
            slider("Sun height", source.sky->sunHeight, {.low = 0, .high = 90, .format = "%.0f°"});
        isMoved |= slider(
            "Direction", environment.rotation, {.low = -180, .high = 180, .format = "%.0f°"}
        );
        isMoved |= slider("Haze", source.sky->haze, {.low = 0, .high = 8});
        isMoved |= slider(
            "Sun size",
            source.sky->sunSize,
            {.low = 0.2F, .high = Sky::widestSun, .format = "%.1f°", .isLogarithmic = true}
        );

        if (isMoved)
        {
            workspace.applySky();
        }
    }
    else if (environment.image)
    {
        isChanged |= slider(
            "Direction", environment.rotation, {.low = -180, .high = 180, .format = "%.0f°"}
        );
    }

    isChanged |= drawBrightness(environment.color, !environment.image);

    if (isChanged)
    {
        workspace.applyScene();
    }
}

auto drawLamps(
    Workspace& workspace, Selection& selection
) -> void
{
    auto& scene = workspace.scene();
    auto isFirst = true;

    for (auto index = 0U; index < scene.materials.size(); ++index)
    {
        auto& material = scene.materials[index];

        if (material.kind != MaterialKind::Light)
        {
            continue;
        }

        if (isFirst)
        {
            groupTitle("Lamps");
            mutedText("Click a lamp in the image to find it here.");
            isFirst = false;
        }

        ImGui::PushID(static_cast<int>(index));

        const auto isSelected = selection.material == index;

        if (isSelected && std::exchange(selection.listedMaterial, index) != index)
        {
            ImGui::SetScrollHereY(0.3F);
        }

        ImGui::BeginGroup();
        auto& texture = scene.textures[material.texture];
        const auto& name = workspace.source().materialNames[index];
        auto isChanged = false;

        if (texture.kind == TextureKind::Solid)
        {
            isChanged |= colorField(name.c_str(), texture.color);
        }
        else
        {
            ImGui::TextUnformatted(name.c_str());
        }

        isChanged |= slider(
            "Intensity",
            material.intensity,
            {.low = 0, .high = 1000, .format = "%.1f", .isLogarithmic = true}
        );
        ImGui::EndGroup();

        if (isSelected)
        {
            const auto margin = scaled(8);
            const auto corner = ImGui::GetItemRectMin();
            const auto end = ImGui::GetItemRectMax();
            auto& canvas = *ImGui::GetWindowDrawList();
            const auto top = canvas.GetClipRectMin();
            const auto bottom = canvas.GetClipRectMax();
            canvas.PushClipRect({top.x - margin, top.y}, {bottom.x + margin, bottom.y});
            canvas.AddRect(
                {corner.x - margin + 1, corner.y - scaled(3)},
                {end.x + margin - 1, end.y + scaled(3)},
                ImGui::GetColorU32(palette::lit),
                scaled(3),
                0,
                scaled(2)
            );
            canvas.PopClipRect();
        }

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
        {
            selection.hoveredMaterial = index;
        }

        ImGui::Dummy({0, scaled(6)});
        ImGui::PopID();

        if (isChanged)
        {
            workspace.applyMaterial(index);
        }
    }
}

} // namespace

auto drawLightPage(
    Workspace& workspace, Selection& selection
) -> void
{
    pageTitle("Light");
    drawSurroundings(workspace);
    drawLamps(workspace, selection);
}

} // namespace raytracer
