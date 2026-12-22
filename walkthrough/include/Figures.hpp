#ifndef WALKTHROUGH_FIGURES_HPP
#define WALKTHROUGH_FIGURES_HPP

#include "raytracer/Scene/Scene.hpp"

#include <filesystem>
#include <string>

namespace walkthrough
{

[[nodiscard]] auto drawFigures(const raytracer::Scene& scene, const std::filesystem::path& folder)
    -> std::string;

} // namespace walkthrough

#endif // WALKTHROUGH_FIGURES_HPP
