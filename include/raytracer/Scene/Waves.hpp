#ifndef RAYTRACER_SCENE_WAVES_HPP
#define RAYTRACER_SCENE_WAVES_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Mesh.hpp"

namespace raytracer
{

struct Waves
{
    // * from the lowest to the highest points, away from exceptional waves.
    float height = 0.1F;

    // * between two crests of the longest waves.
    float length = 2;
    int seed = 1;
};

// * a closed box whose top has waves.
[[nodiscard]] auto wavesMesh(const Vec3& from, const Vec3& to, const Waves& waves) -> Mesh;

} // namespace raytracer

#endif // RAYTRACER_SCENE_WAVES_HPP
