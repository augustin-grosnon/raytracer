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

    // * adds a file after its neighbors and returns its index.
    auto add(const std::filesystem::path& file) -> std::size_t;

    [[nodiscard]] static auto around(const std::filesystem::path& path) -> Result<SceneList>;
};

} // namespace raytracer

#endif // RAYTRACER_APP_SCENELIST_HPP
