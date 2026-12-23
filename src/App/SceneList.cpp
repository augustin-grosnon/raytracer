#include "raytracer/App/SceneList.hpp"

#include "raytracer/Error.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <system_error>
#include <utility>

namespace raytracer
{

namespace
{

// * folders named after a year come last.
auto isNumbered(
    const std::filesystem::path& folder
) -> bool
{
    const auto name = folder.filename().string();
    return !name.empty() && std::isdigit(static_cast<unsigned char>(name.front())) != 0;
}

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

    std::ranges::sort(
        list.files,
        {},
        [](const std::filesystem::path& file) -> std::pair<bool, std::filesystem::path> {
            return {isNumbered(file.parent_path()), file};
        }
    );
}

} // namespace

auto SceneList::add(
    const std::filesystem::path& file
) -> std::size_t
{
    if (const auto known = std::ranges::find(files, file); known != files.end())
    {
        return static_cast<std::size_t>(known - files.begin());
    }

    const auto isSibling = [&](const std::filesystem::path& other) -> bool {
        return other.parent_path() == file.parent_path();
    };
    const auto last = std::ranges::find_last_if(files, isSibling);
    const auto place = last.empty() ? files.end() : std::next(last.begin());
    const auto index = static_cast<std::size_t>(place - files.begin());
    files.insert(place, file);
    current += !last.empty() && index <= current ? 1 : 0;
    return index;
}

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
