#include "raytracer/App/SceneList.hpp"

#include "raytracer/Error.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <system_error>

namespace raytracer
{

namespace
{

template <typename Iterator>
auto addScenes(
    SceneList& list, const std::filesystem::path& folder
) -> void
{
    std::error_code error;

    for (const auto& entry : Iterator(folder, error))
    {
        if (entry.path().extension() == ".cfg")
        {
            list.files.push_back(entry.path());
        }
    }

    std::ranges::sort(list.files);
}

} // namespace

auto SceneList::around(
    const std::filesystem::path& path
) -> Result<SceneList>
{
    SceneList result;

    if (std::filesystem::is_directory(path))
    {
        addScenes<std::filesystem::recursive_directory_iterator>(result, path);

        if (result.files.empty())
        {
            return std::unexpected(Error{std::format("{} has no scene", path.string())});
        }

        return result;
    }

    const auto folder = path.parent_path();
    addScenes<std::filesystem::directory_iterator>(result, folder.empty() ? "." : folder);

    const auto known = std::ranges::find_if(result.files, [&](const auto& file) -> bool {
        return file.filename() == path.filename();
    });

    if (known == result.files.end())
    {
        return SceneList{.files = {path}};
    }

    result.current = static_cast<std::size_t>(known - result.files.begin());
    return result;
}

} // namespace raytracer
