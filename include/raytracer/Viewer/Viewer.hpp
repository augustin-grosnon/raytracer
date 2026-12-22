#ifndef RAYTRACER_VIEWER_VIEWER_HPP
#define RAYTRACER_VIEWER_VIEWER_HPP

#include "raytracer/App/SceneList.hpp"
#include "raytracer/Error.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/RenderSettings.hpp"

#include <filesystem>
#include <functional>

namespace raytracer
{

struct ViewRequest
{
    SceneList scenes;
    DeviceOptions device;
    std::function<void(RenderSettings&)> applyOverrides;
    std::function<std::filesystem::path(const std::filesystem::path& scene)> outputOf;
};

[[nodiscard]] auto view(const ViewRequest& request) -> Result<void>;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_VIEWER_HPP
