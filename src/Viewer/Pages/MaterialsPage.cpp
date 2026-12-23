#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Texture.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <imgui.h>
#include <string>
#include <utility>

namespace raytracer
{

namespace
{

constexpr std::array kindNames{"Diffuse", "Metal", "Glass", "Plastic", "Light"};

auto shownColor(
    const Scene& scene, const Material& material
) -> Vec3
{
    const auto& texture = scene.textures[material.texture];
    return texture.kind == TextureKind::Checker ? scene.textures[texture.even].color
                                                : texture.color;
}

auto drawBall(
    ImDrawList& canvas, ImVec2 center, float radius, const Scene& scene, const Material& material
) -> void
{
    const auto color = shownColor(scene, material);
    const ImVec2 shine{center.x - (radius * 0.35F), center.y - (radius * 0.35F)};

    switch (material.kind)
    {
    case MaterialKind::Glass:
        canvas.AddCircle(center, radius - scaled(0.75F), screenColor(color), 0, scaled(1.5F));
        canvas.AddCircleFilled(shine, radius * 0.2F, colorOf(palette::text));
        break;

    case MaterialKind::Light:
        canvas.AddCircleFilled(center, radius * 0.62F, screenColor(color));
        canvas.AddCircle(center, radius - scaled(0.5F), screenColor(color, 0.6F), 0, scaled(1));
        break;

    case MaterialKind::Metal:
        canvas.AddCircleFilled(center, radius, screenColor(color * 0.35F));
        canvas.PathArcTo(center, radius, 3.4F, 6.0F);
        canvas.PathFillConvex(screenColor(color));
        break;

    case MaterialKind::Plastic:
        canvas.AddCircleFilled(center, radius, screenColor(color));
        canvas.AddCircleFilled(shine, radius * 0.24F, colorOf(palette::text));
        break;

    case MaterialKind::Diffuse:
    case MaterialKind::Boundary:
        canvas.AddCircleFilled(center, radius, screenColor(color));
        break;
    }

    if (material.kind != MaterialKind::Glass && material.kind != MaterialKind::Light)
    {
        canvas.AddCircle(center, radius, colorOf(palette::line));
    }
}

auto drawList(
    Workspace& workspace, Selection& selection
) -> void
{
    const auto& scene = workspace.scene();
    const auto count = std::ranges::count_if(scene.materials, [](const Material& material) -> bool {
        return material.kind != MaterialKind::Boundary;
    });
    const auto rowHeight = ImGui::GetTextLineHeight() + scaled(14);
    const auto shown = static_cast<float>(std::clamp<std::ptrdiff_t>(count, 1, 7));

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});

    if (ImGui::BeginChild("materials", {0, rowHeight * shown}))
    {
        for (auto index = 0U; index < scene.materials.size(); ++index)
        {
            const auto& material = scene.materials[index];

            if (material.kind == MaterialKind::Boundary)
            {
                continue;
            }

            const auto start = ImGui::GetCursorScreenPos();
            const auto width = ImGui::GetContentRegionAvail().x;
            const auto isSelected = selection.material == index;
            ImGui::PushID(static_cast<int>(index));

            if (ImGui::InvisibleButton("material", {width, rowHeight}))
            {
                selection.material = index;
            }

            ImGui::PopID();
            const auto isPointed = ImGui::IsItemHovered();
            auto& canvas = *ImGui::GetWindowDrawList();

            if (isPointed)
            {
                selection.hovered = index;
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }

            if (isSelected || selection.hovered == index)
            {
                canvas.AddRectFilled(
                    start,
                    {start.x + width, start.y + rowHeight},
                    colorOf(isSelected ? palette::lit : palette::hovered),
                    scaled(3)
                );
            }

            const auto& name = workspace.source().materialNames[index];
            const auto middle = start.y + (rowHeight / 2);
            const auto textY = start.y + scaled(7);
            const auto* const kind = kindNames[static_cast<std::size_t>(material.kind)];
            drawBall(canvas, {start.x + scaled(16), middle}, scaled(9), scene, material);
            canvas.AddText(
                {start.x + scaled(34), textY},
                colorOf(isSelected ? palette::onLit : palette::text),
                name.c_str()
            );
            canvas.AddText(
                {start.x + width - ImGui::CalcTextSize(kind).x - scaled(8), textY},
                colorOf(isSelected ? palette::onLit : palette::muted),
                kind
            );
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
}

auto drawColor(
    Scene& scene, const Material& material
) -> bool
{
    auto& texture = scene.textures[material.texture];

    if (texture.kind != TextureKind::Checker)
    {
        return colorField("Color", texture.color);
    }

    auto isChanged = false;
    auto size = 1 / texture.frequency;

    for (const auto& [label, index] :
         {std::pair{"First color", texture.even}, std::pair{"Second color", texture.odd}})
    {
        if (scene.textures[index].kind != TextureKind::Checker)
        {
            isChanged |= colorField(label, scene.textures[index].color);
        }
    }

    if (slider("Square size", size, {.low = 0.01F, .high = 10, .isLogarithmic = true}))
    {
        texture.frequency = 1 / size;
        isChanged = true;
    }

    return isChanged;
}

auto drawFilm(
    Material& material
) -> bool
{
    auto hasFilm = material.filmThickness > 0;
    auto isChanged = false;

    if (toggle("Colored film", hasFilm))
    {
        material.filmThickness = hasFilm ? 400.0F : 0.0F;
        isChanged = true;
    }

    if (hasFilm)
    {
        isChanged |= slider(
            "Film thickness", material.filmThickness, {.low = 50, .high = 1200, .format = "%.0f nm"}
        );
    }

    return isChanged;
}

auto drawEditor(
    Workspace& workspace, std::uint32_t index
) -> void
{
    auto& scene = workspace.scene();
    auto& material = scene.materials[index];
    auto kind = static_cast<int>(material.kind);
    auto isChanged = false;

    groupTitle(workspace.source().materialNames[index]);

    if (choice("kind", kindNames, kind))
    {
        material.kind = static_cast<MaterialKind>(kind);
        isChanged = true;
    }

    isChanged |= drawColor(scene, material);

    if (material.kind == MaterialKind::Light)
    {
        isChanged |= slider(
            "Intensity",
            material.intensity,
            {.low = 0, .high = 1000, .format = "%.1f", .isLogarithmic = true}
        );
    }
    else
    {
        isChanged |= slider("Roughness", material.roughness, {});
    }

    if (material.kind == MaterialKind::Glass || material.kind == MaterialKind::Plastic)
    {
        isChanged |= slider("Refractive index", material.refractiveIndex, {.low = 1, .high = 3});
    }

    if (material.kind == MaterialKind::Glass)
    {
        isChanged |=
            slider("Dispersion", material.dispersion, {.low = 0, .high = 0.3F, .format = "%.3f"});
        auto isThin = material.isThin != 0;

        if (toggle("Thin", isThin))
        {
            material.isThin = isThin ? 1 : 0;
            isChanged = true;
        }
    }

    if (material.kind == MaterialKind::Glass || material.kind == MaterialKind::Metal)
    {
        isChanged |= drawFilm(material);
    }

    if (isChanged)
    {
        workspace.applyMaterial(index);
    }
}

} // namespace

auto drawMaterialsPage(
    Workspace& workspace, Selection& selection
) -> void
{
    pageTitle("Materials");
    drawList(workspace, selection);

    if (selection.material && *selection.material < workspace.scene().materials.size())
    {
        drawEditor(workspace, *selection.material);
    }
    else
    {
        ImGui::Dummy({0, scaled(6)});
        mutedText("Click an object in the image, or a material here.");
    }
}

} // namespace raytracer
