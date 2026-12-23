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
#include <numbers>
#include <optional>
#include <string>
#include <utility>

namespace raytracer
{

namespace
{

struct Kind
{
    const char* name = nullptr;
    MaterialKind kind = MaterialKind::Diffuse;
    bool isLiquid = false;
};

constexpr std::array kinds{
    Kind{.name = "Diffuse", .kind = MaterialKind::Diffuse},
    Kind{.name = "Metal", .kind = MaterialKind::Metal},
    Kind{.name = "Glass", .kind = MaterialKind::Glass},
    Kind{.name = "Liquid", .kind = MaterialKind::Glass, .isLiquid = true},
    Kind{.name = "Plastic", .kind = MaterialKind::Plastic},
    Kind{.name = "Velvet", .kind = MaterialKind::Velvet},
    Kind{.name = "Paper", .kind = MaterialKind::Paper},
    Kind{.name = "Light", .kind = MaterialKind::Light},
};

constexpr auto kindNames = []->std::array<const char*, kinds.size()>
{
    std::array<const char*, kinds.size()> names{};
    std::ranges::transform(kinds, names.begin(), &Kind::name);
    return names;
}
();

auto kindOf(
    const Material& material
) -> std::size_t
{
    const auto* const found = std::ranges::find_if(kinds, [&](const Kind& kind) -> bool {
        return kind.kind == material.kind && kind.isLiquid == isLiquid(material);
    });
    return static_cast<std::size_t>(found - kinds.begin());
}

auto becomeKind(
    Material& material, const Kind& kind
) -> void
{
    if (kind.isLiquid != isLiquid(material))
    {
        material.clearDistance = kind.isLiquid ? 1.0F : 0.0F;
        material.refractiveIndex = kind.isLiquid ? 1.33F : 1.5F;
        material.isThin = 0;
    }

    material.kind = kind.kind;
}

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
        if (isLiquid(material))
        {
            canvas.PathArcTo(center, radius, 0, std::numbers::pi_v<float>);
            canvas.PathFillConvex(screenColor(color));
        }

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

    case MaterialKind::Velvet:
        canvas.AddCircleFilled(center, radius, screenColor(color));
        canvas.AddCircleFilled(center, radius * 0.6F, screenColor(color * 0.4F));
        break;

    case MaterialKind::Paper:
        canvas.AddCircleFilled(center, radius, screenColor(color, 0.55F));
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
                selection.object.reset();
                selection.material = index;
            }

            ImGui::PopID();

            if (isSelected && std::exchange(selection.listedMaterial, index) != index)
            {
                ImGui::SetScrollHereY();
            }

            const auto isPointed = ImGui::IsItemHovered();
            auto& canvas = *ImGui::GetWindowDrawList();

            if (isPointed)
            {
                selection.hoveredMaterial = index;
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }

            if (isSelected || selection.hoveredMaterial == index)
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
            const auto* const kind = kindNames.at(kindOf(material));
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

    if (texture.kind != TextureKind::Checker || isLiquid(material))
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
    auto kind = static_cast<int>(kindOf(material));
    auto isChanged = false;

    if (choice("kind", kindNames, kind, 4))
    {
        becomeKind(material, kinds.at(static_cast<std::size_t>(kind)));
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
    else if (material.kind != MaterialKind::Paper)
    {
        isChanged |= slider("Roughness", material.roughness, {});
    }

    if (material.kind == MaterialKind::Metal)
    {
        isChanged |= slider("Brushed", material.brushed, {});
    }

    if (material.kind == MaterialKind::Paper)
    {
        isChanged |= slider("Light through", material.through, {});
    }

    if (isLiquid(material))
    {
        isChanged |= slider(
            "Clear distance",
            material.clearDistance,
            {.low = 0.01F, .high = 100, .isLogarithmic = true}
        );
        isChanged |= slider(
            "Cloudiness", material.cloudiness, {.low = 0, .high = 50, .isLogarithmic = true}
        );
    }

    if (material.kind == MaterialKind::Glass || material.kind == MaterialKind::Plastic)
    {
        isChanged |= slider("Refractive index", material.refractiveIndex, {.low = 1, .high = 3});
    }

    if (material.kind == MaterialKind::Glass && !isLiquid(material))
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

struct NewObject
{
    Icon icon;
    const char* name;
    const char* definition;
};

constexpr std::array newObjects{
    NewObject{
        .icon = Icon::Sphere,
        .name = "Sphere",
        .definition = R"({ type = "sphere"; center = [0.0, 1.0, 0.0]; radius = 1.0; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Box,
        .name = "Box",
        .definition = R"({ type = "box"; from = [-1.0, 0.0, -1.0]; to = [1.0, 2.0, 1.0]; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Cylinder,
        .name = "Cylinder",
        .definition =
            R"({ type = "cylinder"; center = [0.0, 0.0, 0.0]; radius = 1.0; height = 2.0; )"
            R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Cone,
        .name = "Cone",
        .definition = R"({ type = "cone"; center = [0.0, 0.0, 0.0]; radius = 1.0; height = 2.0; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Waves,
        .name = "Water",
        .definition = R"({ type = "waves"; from = [-2.0, 0.0, -2.0]; to = [2.0, 1.0, 2.0]; )"
                      R"(material = { type = "liquid"; }; })",
    },
    NewObject{
        .icon = Icon::Torus,
        .name = "Torus",
        .definition =
            R"({ type = "torus"; center = [0.0, 0.0, 0.0]; radius = 1.0; tubeRadius = 0.35; )"
            R"(transforms = ({ rotate = 90.0; axis = "x"; }); )"
            R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Menger,
        .name = "Menger sponge",
        .definition = R"({ type = "menger"; center = [0.0, 1.0, 0.0]; size = 2.0; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Sierpinski,
        .name = "Sierpinski pyramid",
        .definition = R"({ type = "sierpinski"; center = [0.0, 0.0, 0.0]; size = 2.0; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Tanglecube,
        .name = "Tanglecube",
        .definition = R"({ type = "tanglecube"; center = [0.0, 1.0, 0.0]; size = 2.0; )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Moebius,
        .name = "Moebius strip",
        .definition = R"({ type = "moebius"; center = [0.0, 1.0, 0.0]; radius = 0.8; width = 0.5; )"
                      R"(transforms = ({ rotate = 60.0; axis = "x"; }); )"
                      R"(material = { type = "diffuse"; color = [0.8, 0.8, 0.8]; }; })",
    },
    NewObject{
        .icon = Icon::Lamp,
        .name = "Lamp",
        .definition = R"({ type = "sphere"; center = [0.0, 1.0, 0.0]; radius = 1.0; )"
                      R"(material = { type = "light"; intensity = 10.0; }; })",
    },
};

auto select(
    const Workspace& workspace, Selection& selection, std::optional<std::uint32_t> object
) -> void
{
    if (object)
    {
        selection.object = object;
        selection.material = workspace.materialOf(*object);
    }
}

auto drawNewObjects(
    Workspace& workspace, Selection& selection
) -> void
{
    groupTitle("Add");

    constexpr auto perRow = 6U;

    for (auto index = 0U; index < newObjects.size(); ++index)
    {
        const auto& [icon, name, definition] = newObjects.at(index);

        if (index % perRow != 0)
        {
            ImGui::SameLine();
        }

        if (iconButton(name, icon, name))
        {
            select(workspace, selection, workspace.addObject(definition));
        }
    }

    mutedText("Drop an OBJ or glTF file on the window to add a mesh.");
}

auto drawOperations(
    Workspace& workspace, Selection& selection, std::uint32_t object
) -> void
{
    const auto width = (ImGui::GetContentRegionAvail().x - scaled(8)) / 2;

    if (button("Duplicate", width))
    {
        select(workspace, selection, workspace.duplicateObject(object));
    }

    ImGui::SameLine(0, scaled(8));
    ImGui::BeginDisabled(!workspace.canRemoveObject());

    if (button("Delete", width))
    {
        workspace.removeObject(object);
        selection.object.reset();
        selection.material.reset();
    }

    ImGui::EndDisabled();
}

auto drawPlacement(
    Workspace& workspace, std::uint32_t index
) -> void
{
    auto& object = workspace.scene().objects[index];
    auto& [move, turn, size] = object.placement;
    const auto far = workspace.reach() * 1.5F;
    const SliderRange range{.low = -far, .high = far};

    groupTitle(object.name);
    auto isChanged = slider("Move on X", move.x, range);
    isChanged |= slider("Move up", move.y, range);
    isChanged |= slider("Move on Z", move.z, range);
    isChanged |= slider("Turn", turn, {.low = -180, .high = 180, .format = "%.0f°"});
    isChanged |= slider("Size", size, {.low = 0.01F, .high = 100, .isLogarithmic = true});

    if (button("Back to its place", -1))
    {
        object.placement = {};
        isChanged = true;
    }

    if (isChanged)
    {
        workspace.applyPlacement(index);
    }
}

} // namespace

auto drawObjectsPage(
    Workspace& workspace, Selection& selection
) -> void
{
    pageTitle("Objects");

    if (selection.object && selection.material)
    {
        drawPlacement(workspace, *selection.object);
        drawOperations(workspace, selection, *selection.object);

        if (!selection.object || !selection.material)
        {
            return;
        }

        const auto& object = workspace.scene().objects[*selection.object].name;
        const auto& material = workspace.source().materialNames[*selection.material];
        groupTitle(object == material ? "Material" : "Material " + material);
        drawEditor(workspace, *selection.material);
        return;
    }

    mutedText("Click an object in the image to change it.");
    drawNewObjects(workspace, selection);

    if (selection.object)
    {
        return;
    }

    groupTitle("Materials");
    drawList(workspace, selection);

    if (selection.material)
    {
        groupTitle(workspace.source().materialNames[*selection.material]);
        drawEditor(workspace, *selection.material);
    }
}

} // namespace raytracer
