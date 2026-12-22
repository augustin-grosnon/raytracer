#include "raytracer/Cpu/LightChoice.hpp"

#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>

namespace raytracer
{

namespace
{

auto weightOf(
    const Light& light, const Vec3& from
) -> float
{
    const auto toLight = light.center - from;
    const auto distanceSquared = dot(toLight, toLight);

    if (light.kind == LightKind::Sphere)
    {
        return light.power / std::max(distanceSquared, light.radius * light.radius);
    }

    const auto height = -dot(toLight, light.normal);

    if (light.kind == LightKind::Environment || height <= 0)
    {
        return 0;
    }

    constexpr auto smallestCosine = 0.1F;
    const auto cosine = std::max(height / std::sqrt(distanceSquared), smallestCosine);
    return light.power * cosine / std::max(distanceSquared, light.area);
}

struct Weights
{
    std::array<float, mostWeighedLights> values{};
    float total = 0;

    Weights(
        std::span<const Light> lights, const Vec3& from
    )
    {
        for (auto index = std::size_t{0}; index < lights.size(); ++index)
        {
            values[index] = weightOf(lights[index], from);
            total += values[index];
        }

        if (lights.back().kind == LightKind::Environment)
        {
            const auto weight = total > 0 ? total : 1;
            values[lights.size() - 1] = weight;
            total += weight;
        }
    }
};

} // namespace

auto chooseLight(
    const PreparedScene& prepared, const Vec3& from, Sampler& sampler
) -> std::optional<LightChoice>
{
    const auto& lights = prepared.lights;

    if (lights.size() <= 1)
    {
        return lights.empty() ? std::nullopt : std::optional(LightChoice{});
    }

    const auto random = sampler.next1D();

    if (lights.size() > mostWeighedLights)
    {
        const auto index = prepared.lightChoice.pick(random);
        return LightChoice{.index = index, .probability = lights[index].probability};
    }

    const Weights weights(lights, from);
    auto left = random * weights.total;
    std::optional<LightChoice> result;

    for (auto index = std::size_t{0}; index < lights.size(); ++index)
    {
        if (const auto weight = weights.values[index]; weight > 0)
        {
            result = {.index = index, .probability = weight / weights.total};
            left -= weight;

            if (left < 0)
            {
                break;
            }
        }
    }

    return result;
}

auto lightProbability(
    const PreparedScene& prepared, std::size_t index, const Vec3& from
) -> float
{
    const auto& lights = prepared.lights;

    if (lights.size() == 1 || lights.size() > mostWeighedLights)
    {
        return lights[index].probability;
    }

    const Weights weights(lights, from);
    return weights.total > 0 ? weights.values[index] / weights.total : 0;
}

} // namespace raytracer
