#ifndef RAYTRACER_SCENE_PREPAREDSCENE_HPP
#define RAYTRACER_SCENE_PREPAREDSCENE_HPP

#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <vector>

namespace raytracer
{

struct PreparedScene
{
    Scene scene;
    std::vector<Light> lights;
    AliasTable lightChoice;
    AliasTable environmentTexels;

    [[nodiscard]] static auto from(Scene scene) -> PreparedScene;

    [[nodiscard]] auto mediaAround(const Vec3& point) const -> std::uint32_t;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_PREPAREDSCENE_HPP
