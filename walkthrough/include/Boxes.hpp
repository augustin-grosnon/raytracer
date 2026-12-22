#ifndef WALKTHROUGH_BOXES_HPP
#define WALKTHROUGH_BOXES_HPP

#include "raytracer/Scene/Scene.hpp"

#include <string>

namespace walkthrough
{

[[nodiscard]] auto boxesOf(const raytracer::Scene& scene) -> std::string;

} // namespace walkthrough

#endif // WALKTHROUGH_BOXES_HPP
