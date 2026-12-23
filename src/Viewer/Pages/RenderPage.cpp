#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <imgui.h>
#include <string>
#include <string_view>

namespace raytracer
{

namespace
{

auto drawSize(
    Extent& size
) -> bool
{
    const auto ratio = static_cast<double>(size.height) / size.width;
    auto width = size.width;

    if (!slider(
            "Width", width, {.low = 160, .high = 3840, .format = "%d px", .isLogarithmic = true}
        ))
    {
        return false;
    }

    size = {.width = width, .height = std::max(1, static_cast<int>(std::lround(width * ratio)))};
    return true;
}

auto drawBounces(
    Workspace& workspace
) -> void
{
    auto& depth = workspace.scene().settings.depth;
    slider("Most bounces", depth, {.low = 1, .high = 100, .format = "%d", .isLogarithmic = true});

    // * the GPU program depends on it, so it waits for the final value.
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
        workspace.applyScene();
    }
}

// * without the trademarks and the clock speed.
auto shortName(
    std::string name
) -> std::string
{
    for (const std::string_view part : {"(R)", "(TM)"})
    {
        while (name.contains(part))
        {
            name.erase(name.find(part), part.size());
        }
    }

    return name.substr(0, name.find(" @"));
}

} // namespace

auto drawRenderPage(
    Workspace& workspace
) -> void
{
    static constexpr std::array devices{"GPU", "CPU"};
    static constexpr std::array curves{"Clip", "ACES film"};

    auto& settings = workspace.scene().settings;
    auto isChanged = false;

    pageTitle("Render");

    groupTitle("Quality");
    isChanged |= slider(
        "Samples per pixel",
        settings.samples,
        {.low = 1, .high = 16384, .format = "%d", .isLogarithmic = true}
    );
    isChanged |= slider(
        "Stop below this noise",
        settings.noiseThreshold,
        {.low = 0, .high = 0.3F, .format = settings.noiseThreshold > 0 ? "%.3f" : "Never"}
    );
    drawBounces(workspace);
    isChanged |= drawSize(settings.size);
    isChanged |= toggle("Smooth the noise", settings.denoise);

    groupTitle("Colors");
    isChanged |= slider(
        "Exposure", settings.display.exposure, {.low = -6, .high = 6, .format = "%+.1f stops"}
    );
    auto curve = static_cast<int>(settings.display.toneMapping);

    if (choice("curve", curves, curve))
    {
        settings.display.toneMapping = static_cast<Display::ToneMapping>(curve);
        isChanged = true;
    }

    groupTitle("Device");
    auto device = workspace.isOnCpu() ? 1 : 0;

    if (choice("device", devices, device))
    {
        workspace.useCpu(device == 1);
    }

    mutedText(shortName(workspace.live().device().name));

    if (isChanged)
    {
        workspace.applyQuality();
    }

    ImGui::Dummy({0, scaled(10)});
    const auto width = (ImGui::GetContentRegionAvail().x - scaled(8)) / 2;

    if (button("Save image", width))
    {
        workspace.saveImage();
    }

    ImGui::SameLine();

    if (button("Save scene", width))
    {
        workspace.saveScene();
    }

    tooltip("Writes a new scene file with your changes");
}

} // namespace raytracer
