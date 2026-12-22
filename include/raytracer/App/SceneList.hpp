#ifndef RAYTRACER_APP_SCENELIST_HPP
#define RAYTRACER_APP_SCENELIST_HPP

#include "raytracer/Error.hpp"

#include <cstddef>
#include <filesystem>
#include <vector>

namespace raytracer
{

struct SceneList
{
    std::vector<std::filesystem::path> files;
    std::size_t current = 0;

    [[nodiscard]] static auto around(const std::filesystem::path& path) -> Result<SceneList>;
};

} // namespace raytracer

#endif // RAYTRACER_APP_SCENELIST_HPP
