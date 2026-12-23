#ifndef RAYTRACER_SCENE_CAUSTICTARGET_HPP
#define RAYTRACER_SCENE_CAUSTICTARGET_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstddef>
#include <vector>

namespace raytracer
{

struct Scene;

// * a sphere around glass or mirrors, where lamps aim the light they send.
// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct CausticTarget
{
    Vec3 center;
    float radius = 0;
};

[[nodiscard]] auto causticTargetsOf(const Scene& scene) -> std::vector<CausticTarget>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_CAUSTICTARGET_HPP
