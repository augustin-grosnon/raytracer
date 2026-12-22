#ifndef RAYTRACER_VIEWER_VIEWER_HPP
#define RAYTRACER_VIEWER_VIEWER_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/SceneLoader.hpp"

#include <filesystem>
#include <functional>

namespace raytracer
{

struct ViewRequest
{
    std::filesystem::path scene;
    std::filesystem::path output;
    DeviceOptions device;
    std::function<void(RenderSettings&)> applyOverrides;
};

[[nodiscard]] auto view(const ViewRequest& request, LoadedScene loaded) -> Result<void>;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_VIEWER_HPP
