#ifndef RAYTRACER_SCENE_MEDIUM_HPP
#define RAYTRACER_SCENE_MEDIUM_HPP

#include <cstdint>

namespace raytracer
{

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct Medium
{
    float density = 1;
    std::uint32_t texture = 0;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_MEDIUM_HPP
