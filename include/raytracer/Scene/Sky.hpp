#ifndef RAYTRACER_SCENE_SKY_HPP
#define RAYTRACER_SCENE_SKY_HPP

#include "raytracer/Scene/Environment.hpp"

namespace raytracer
{

// * the light of the sun after its way through the air of the Earth.
struct Sky
{
    static constexpr auto lowestSun = 0.0F;
    static constexpr auto widestSun = 20.0F;

    float sunHeight = 35;
    float sunSize = 0.53F;
    float haze = 1;

    [[nodiscard]] auto paint(float rotation) const -> Environment;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SKY_HPP
