#ifndef RAYTRACER_SCENE_LIGHTTREE_HPP
#define RAYTRACER_SCENE_LIGHTTREE_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace raytracer
{

struct Scene;

// * lamps close to each other, inside a sphere, that all shine within a cone.
// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct LightNode
{
    static constexpr auto leafBit = std::uint32_t{1} << 31;

    Vec3 center;
    float radius = 0;
    Vec3 axis;
    float spreadCosine = 1;
    float power = 0;

    // * the first of two children, or the light of a leaf.
    std::uint32_t next = 0;

    // * how much light the node may send to a point, 0 only when it sends none.
    [[nodiscard]] auto importance(const Vec3& from) const -> float;
};

// * from Conty Estevez and Kulla 2018. Also writes the path from the root into each light.
[[nodiscard]] auto lightTreeOf(const Scene& scene, std::span<Light> lights)
    -> std::vector<LightNode>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_LIGHTTREE_HPP
