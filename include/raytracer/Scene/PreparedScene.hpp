#ifndef RAYTRACER_SCENE_PREPAREDSCENE_HPP
#define RAYTRACER_SCENE_PREPAREDSCENE_HPP

#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/CausticTarget.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/LightTree.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <vector>

namespace raytracer
{

struct PreparedScene
{
    Scene scene;
    std::vector<Light> lights;
    LightTree lightTree;
    AliasTable lightChoice;
    AliasTable environmentTexels;

    // * chance to pick the sun when the light comes from the environment.
    float sunShare = 0;

    std::vector<CausticTarget> causticTargets;

    // * from here, the light of the environment enters the whole scene.
    float reach = 0;

    bool absorbs = false;

    [[nodiscard]] static auto from(Scene scene) -> PreparedScene;

    [[nodiscard]] auto mediaAround(const Vec3& point) const -> std::uint32_t;

private:

    auto prepareCaustics() -> void;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_PREPAREDSCENE_HPP
