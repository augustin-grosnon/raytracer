#include "raytracer/Scene/Loading/FileResolver.hpp"

#include "raytracer/Scene/Loading/SettingReader.hpp"

#include <filesystem>
#include <format>
#include <utility>

namespace raytracer
{

auto FileResolver::enter(
    const std::filesystem::path& folder
) -> std::filesystem::path
{
    return std::exchange(folder_, folder);
}

auto FileResolver::resolve(
    const Setting& setting
) const -> std::filesystem::path
{
    const std::filesystem::path name = toText(setting);

    for (auto folder = std::filesystem::absolute(folder_);; folder = folder.parent_path())
    {
        if (std::filesystem::exists(folder / name))
        {
            return (folder / name).lexically_normal();
        }

        if (folder == folder.parent_path())
        {
            throw SceneError(setting, std::format("file not found: {}", name.string()));
        }
    }
}

} // namespace raytracer
