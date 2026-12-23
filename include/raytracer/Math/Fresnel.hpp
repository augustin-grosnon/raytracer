#ifndef RAYTRACER_MATH_FRESNEL_HPP
#define RAYTRACER_MATH_FRESNEL_HPP

#include <cmath>

namespace raytracer
{

[[nodiscard]] inline auto dielectricReflectance(
    float cosineIn, float ratio
) -> float
{
    const auto sineSquared = ratio * ratio * (1 - (cosineIn * cosineIn));

    if (sineSquared >= 1)
    {
        return 1;
    }

    const auto cosineOut = std::sqrt(1 - sineSquared);
    const auto parallel = (cosineIn - (ratio * cosineOut)) / (cosineIn + (ratio * cosineOut));
    const auto perpendicular = ((ratio * cosineIn) - cosineOut) / ((ratio * cosineIn) + cosineOut);

    return ((parallel * parallel) + (perpendicular * perpendicular)) / 2;
}

} // namespace raytracer

#endif // RAYTRACER_MATH_FRESNEL_HPP
