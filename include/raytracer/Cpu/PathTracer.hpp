#ifndef RAYTRACER_CPU_PATHTRACER_HPP
#define RAYTRACER_CPU_PATHTRACER_HPP

#include "raytracer/Cpu/Bsdf.hpp"
#include "raytracer/Cpu/LightSampling.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Textures.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace raytracer
{

struct PathResult
{
    Vec3 radiance;
    Vec3 albedo;
    Vec3 normal;
    float distance = 0;
};

enum class PathEvent : std::uint8_t
{
    Escape,
    Light,
    Scatter,
    Specular,
    Volume
};

// * a look at a point of a lamp, to know if its light arrives.
struct LampCheck
{
    Vec3 target;
    bool isMade = false;
    bool isReached = false;
};

struct PathVertex
{
    PathEvent event = PathEvent::Escape;
    std::uint32_t material = 0;
    Vec3 point;
    Vec3 normal;
    Vec3 throughput;
    Vec3 added;
    LampCheck check;
};

struct NoObserver
{
    auto operator()(
        const PathVertex& /*vertex*/
    ) const -> void
    {
    }
};

class PathTracer
{
public:

    // * without lamp paths, camera paths count all the light instead of leaving some to them.
    PathTracer(
        const PreparedScene& prepared, const Traversal& traversal, bool hasLampPaths = true
    )
        : hasCaustics_(hasLampPaths && !prepared.causticTargets.empty())
        , prepared_(prepared)
        , scene_(prepared.scene)
        , bvh_(CpuBvh::from(prepared.scene))
        , traversal_(traversal)
    {
    }

    template <typename Observer = NoObserver>
    [[nodiscard]] auto trace(
        Ray ray, std::uint32_t media, Sampler& sampler, const Observer& observe = {}
    ) const -> PathResult
    {
        PathResult result;
        Vec3 throughput{1};
        std::optional<float> density;
        std::optional<float> wavelength;
        auto isFirst = true;
        auto startsRough = false;
        auto traveled = 0.0F;

        const auto describe = [&](const Vec3& albedo,
                                  const Vec3& normal,
                                  float distance,
                                  bool isRough = false) -> void {
            if (isFirst)
            {
                startsRough = isRough;
                result.albedo = albedo;
                result.normal = normal;
                result.distance = distance > 0 ? traveled + distance : 0;
                isFirst = false;
            }
        };

        for (auto bounce = 0; bounce < scene_.settings.depth;)
        {
            const auto hit = traversal_.closest(bvh_, ray);
            const auto isLast = bounce + 1 == scene_.settings.depth;

            const auto distance = mediumDistance(media, sampler);
            throughput *= clearness(media, std::min(distance, hit.distance));

            if (distance < hit.distance)
            {
                const auto point = ray.at(distance);
                const auto& medium = pickMedium(media, sampler);
                const auto color = textureColor(scene_, medium.texture, {}, point);

                if (isFirst)
                {
                    startsRough = true;
                    isFirst = false;
                    describeBehind(result, ray, hit, color);
                    result.distance += result.distance > 0 ? traveled : 0;
                }

                throughput *= color;

                const auto [added, check] =
                    isLast ? DirectLight{}
                           : lightInVolume(point, ray.direction, medium.forward, media, sampler);
                result.radiance += throughput * added;
                observe(
                    {.event = PathEvent::Volume,
                     .point = point,
                     .throughput = throughput,
                     .added = throughput * added,
                     .check = check}
                );

                const auto next = scatter(ray.direction, medium.forward, sampler.next2D());
                density = scatterDensity(dot(ray.direction, next), medium.forward);
                ray = {.origin = point, .direction = next};
            }
            else if (hit.isMiss())
            {
                const auto color = environmentColor(scene_.environment, ray.direction);
                const auto weight =
                    density ? balance(
                                  *density, environmentDensity(prepared_, ray.origin, ray.direction)
                              )
                            : exactWeight(startsRough, scene_.environment.image.has_value());
                describe(minimum(color, Vec3{1}), {}, 0);
                result.radiance += throughput * color * weight;
                observe(
                    {.event = PathEvent::Escape,
                     .point = ray.at(1e4F),
                     .throughput = throughput,
                     .added = throughput * color * weight}
                );
                break;
            }
            else
            {
                const auto surface = Surface::at(scene_, ray, hit);
                const auto& material = scene_.materials[surface.material];

                if (material.kind == MaterialKind::Boundary)
                {
                    media = across(surface, ray.direction, media);
                    ray.origin = surface.leave(ray.direction).origin;
                    traveled += hit.distance;
                    continue;
                }

                auto color =
                    textureColor(scene_, material.texture, surface.uv, surface.texturePoint());

                if (material.kind == MaterialKind::Light)
                {
                    const auto emitted = surface.isFront ? color * material.intensity : Vec3{};
                    const auto weight =
                        density ? balance(
                                      *density,
                                      lightDensity(prepared_, ray.origin, ray.direction, surface)
                                  )
                                : exactWeight(startsRough, surface.light != none);
                    describe(minimum(emitted, Vec3{1}), surface.shading.normal, hit.distance);
                    result.radiance += throughput * emitted * weight;
                    observe(
                        {.event = PathEvent::Light,
                         .material = surface.material,
                         .point = surface.point,
                         .throughput = throughput,
                         .added = throughput * emitted * weight}
                    );
                    break;
                }

                const auto split = splitColors(material, color, wavelength, sampler);
                const auto bsdf = Bsdf::from(material, color, surface.isFront, split);
                const auto out = surface.shading.toLocal(-ray.direction);
                describe(
                    material.kind == MaterialKind::Glass ? Vec3{1} : color,
                    surface.shading.normal,
                    hit.distance,
                    !bsdf.isFocusing
                );

                // ! traceCaustic counts the lamps seen from here, like in exactWeight.
                const auto isLeftToLamps = startsRough && bsdf.isFocusing && hasCaustics_;

                if (!bsdf.isExact && !isLast && !isLeftToLamps)
                {
                    const auto [added, check] = lightOnSurface(surface, bsdf, out, media, sampler);
                    result.radiance += throughput * added;
                    observe(
                        {.event = PathEvent::Scatter,
                         .material = surface.material,
                         .point = surface.point,
                         .normal = surface.outward,
                         .throughput = throughput,
                         .added = throughput * added,
                         .check = check}
                    );
                }
                else
                {
                    observe(
                        {.event = PathEvent::Specular,
                         .material = surface.material,
                         .point = surface.point,
                         .normal = surface.outward,
                         .throughput = throughput}
                    );
                }

                const auto sample = bsdf.sample(out, sampler);

                if (!sample)
                {
                    break;
                }

                const auto direction = normalize(surface.shading.toWorld(sample->direction));
                const auto isTransmitted = sample->direction.z < 0;
                const auto isAcross = (dot(direction, surface.outward) < 0) == surface.isFront;

                if (isTransmitted != isAcross)
                {
                    break;
                }

                if (isTransmitted)
                {
                    wavelength = split;
                    media = across(surface, direction, media);
                }

                throughput *= sample->weight;
                ray = surface.leave(direction);
                density = sample->isExact || isLeftToLamps ? std::nullopt
                                                           : std::optional(sample->density);
            }

            if (++bounce > roulettePatience && !survives(throughput, sampler))
            {
                break;
            }
        }

        return result;
    }

    // * sends light from a lamp to glass and mirrors, and adds it to the pixels that see where it
    // * lands. Other threads can add to the same pixels.
    auto traceCaustic(
        const CameraRays& camera,
        Extent size,
        Sampler& sampler,
        std::span<Vec4> pixels,
        const std::function<void(const PathVertex&)>& observe = {}
    ) const -> void;

    struct Sight
    {
        Surface surface;
        Hit hit;
    };

    // * the first surface along a ray, past the limits of fog.
    [[nodiscard]] auto look(Ray ray) const -> std::optional<Sight>;

private:

    struct DirectLight
    {
        Vec3 color;
        LampCheck check;
    };

    // * a direction around the one of the light, from Henyey and Greenstein 1941.
    [[nodiscard]] static auto scatter(const Vec3& direction, float forward, const Vec2& random)
        -> Vec3;

    [[nodiscard]] static auto scatterDensity(float cosine, float forward) -> float;

    // * the wavelength that glass bends. A path that did not have one takes its color.
    [[nodiscard]] static auto splitColors(
        const Material& material, Vec3& color, std::optional<float> wavelength, Sampler& sampler
    ) -> std::optional<float>;

    // * describes what fog hides, which varies less between samples than the fog itself.
    auto describeBehind(PathResult& result, const Ray& ray, const Hit& hit, const Vec3& fog) const
        -> void;

    [[nodiscard]] static auto survives(Vec3& throughput, Sampler& sampler) -> bool;

    [[nodiscard]] static auto
    across(const Surface& surface, const Vec3& direction, std::uint32_t media) -> std::uint32_t;

    [[nodiscard]] auto totalDensity(std::uint32_t media) const -> float;

    [[nodiscard]] auto mediumDistance(std::uint32_t media, Sampler& sampler) const -> float;

    [[nodiscard]] auto pickMedium(std::uint32_t media, Sampler& sampler) const -> const Medium&;

    // * the light left after a distance, from what the media absorb.
    [[nodiscard]] auto clearness(std::uint32_t media, float distance) const -> Vec3;

    // ! aims again from the start, which is not exactly on the surface. With the direction seen
    // ! from the surface, a lamp close to it would block its own light.
    [[nodiscard]] auto visibility(const Vec3& start, const Vec3& target, std::uint32_t media) const
        -> Vec3;

    [[nodiscard]] auto visibility(Ray ray, float distance, std::uint32_t media) const -> Vec3;

    [[nodiscard]] auto lightInVolume(
        const Vec3& point,
        const Vec3& direction,
        float forward,
        std::uint32_t media,
        Sampler& sampler
    ) const -> DirectLight;

    [[nodiscard]] auto lightOnSurface(
        const Surface& surface,
        const Bsdf& bsdf,
        const Vec3& out,
        std::uint32_t media,
        Sampler& sampler
    ) const -> DirectLight;

    static constexpr auto roulettePatience = 3;

    // ! traceCaustic already counts the lamps that a camera path reaches off a rough surface
    // ! and then through glass or mirrors only.
    [[nodiscard]] auto exactWeight(
        bool startsRough, bool isSampledLight
    ) const -> float
    {
        return startsRough && isSampledLight && hasCaustics_ ? 0 : 1;
    }

    [[nodiscard]] static auto balance(
        float density, float other
    ) -> float
    {
        const auto ratio = other / density;
        return 1 / (1 + (ratio * ratio));
    }

    bool hasCaustics_;
    const PreparedScene& prepared_;
    const Scene& scene_;
    CpuBvh bvh_;
    Traversal traversal_;
};

} // namespace raytracer

#endif // RAYTRACER_CPU_PATHTRACER_HPP
