#ifndef WALKTHROUGH_PATHS_HPP
#define WALKTHROUGH_PATHS_HPP

#include "raytracer/Scene/Scene.hpp"

#include <string>

namespace walkthrough
{

[[nodiscard]] auto pathsOf(const raytracer::Scene& scene) -> std::string;

} // namespace walkthrough

#endif // WALKTHROUGH_PATHS_HPP
