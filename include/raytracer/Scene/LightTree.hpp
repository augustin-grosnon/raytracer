#ifndef RAYTRACER_SCENE_LIGHTTREE_HPP
#define RAYTRACER_SCENE_LIGHTTREE_HPP

#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"

#include <cstdint>
#include <vector>

namespace raytracer
{

struct Scene;

// ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
struct LightNode
{
    static constexpr auto leafBit = std::uint32_t{1} << 31;

    Vec3 center;
    float radius = 0;
    Vec3 axis;
    float spreadCosine = 1;
    float power = 0;
    std::uint32_t next = 0;
    std::uint32_t count = 0;

    [[nodiscard]] auto importance(const Vec3& from) const -> float;
};

// * from Conty Estevez and Kulla 2018.
struct LightTree
{
    std::vector<LightNode> nodes;

    // * one per light, with an alias counted from the first light of the leaf.
    std::vector<AliasTable::Entry> choices;

    // ! puts the lights in the order of the leaves, and the environment last.
    [[nodiscard]] static auto from(Scene& scene, std::vector<Light>& lights) -> LightTree;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_LIGHTTREE_HPP
