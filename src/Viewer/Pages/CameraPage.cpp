#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <imgui.h>

namespace raytracer
{

auto drawCameraPage(
    Workspace& workspace, Selection& selection
) -> void
{
    static constexpr std::array shapes{"Round", "5 sides", "6 sides", "8 sides"};
    static constexpr std::array blades{0, 5, 6, 8};

    auto& lens = workspace.camera().lens();
    const auto reach = workspace.reach();
    auto isChanged = false;

    pageTitle("Camera");
    isChanged |=
        slider("Field of view", lens.fieldOfView, {.low = 5, .high = 120, .format = "%.0f°"});

    groupTitle("Lens");
    isChanged |= slider(
        "Aperture",
        lens.aperture,
        {.low = 0, .high = reach * 0.2F, .format = "%.3f", .isLogarithmic = true}
    );
    ImGui::BeginDisabled(lens.aperture <= 0);
    auto focus = lens.focusDistance > 0 ? lens.focusDistance : length(lens.target - lens.position);

    if (slider(
            "Focus distance",
            focus,
            {.low = reach * 0.02F, .high = reach * 10, .isLogarithmic = true}
        ))
    {
        lens.focusDistance = focus;
        isChanged = true;
    }

    if (button(
            selection.isPickingFocus ? "Click what should be sharp" : "Pick the focus in the image",
            -1
        ))
    {
        selection.isPickingFocus = !selection.isPickingFocus;
    }

    const auto* const known = std::ranges::find(blades, lens.blades);
    auto shape = known != blades.end() ? static_cast<int>(known - blades.begin()) : -1;
    ImGui::Dummy({0, scaled(2)});

    if (choice("blades", shapes, shape, 2))
    {
        lens.blades = blades[static_cast<std::size_t>(shape)];
        isChanged = true;
    }

    ImGui::EndDisabled();

    groupTitle("Position");
    slider(
        "Speed",
        workspace.speed(),
        {.low = reach * 0.02F, .high = reach * 20, .isLogarithmic = true}
    );
    isChanged |= slider("Hide what is closer than", lens.cut, {.low = 0, .high = reach});

    if (button("Back to the start", -1))
    {
        workspace.resetCamera();
    }

    if (isChanged)
    {
        workspace.applyCamera();
    }
}

} // namespace raytracer
