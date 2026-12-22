#ifndef RAYTRACER_SCENE_LOADING_FILERESOLVER_HPP
#define RAYTRACER_SCENE_LOADING_FILERESOLVER_HPP

#include "raytracer/Scene/Loading/SettingReader.hpp"

#include <filesystem>

namespace raytracer
{

class FileResolver
{
public:

    [[nodiscard]] auto enter(const std::filesystem::path& folder) -> std::filesystem::path;

    [[nodiscard]] auto resolve(const Setting& setting) const -> std::filesystem::path;

private:

    std::filesystem::path folder_;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LOADING_FILERESOLVER_HPP
