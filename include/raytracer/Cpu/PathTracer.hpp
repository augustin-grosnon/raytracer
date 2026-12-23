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
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstdint>
#include <numbers>
#include <optional>
#include <span>

namespace raytracer
{

struct PathResult
{
    Vec3 radiance;
    Vec3 albedo;
    Vec3 normal;
};

enum class PathEvent : std::uint8_t
{
    Escape,
    Light,
    Scatter,
    Specular,
    Volume
};

struct PathVertex
{
    PathEvent event = PathEvent::Escape;
    MaterialKind material = MaterialKind::Diffuse;
    Vec3 point;
    Vec3 throughput;
    Vec3 added;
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

    PathTracer(
        const PreparedScene& prepared, const Traversal& traversal
    )
        : prepared_(prepared)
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
        auto isFirst = true;
        auto startsRough = false;

        const auto describe =
            [&](const Vec3& albedo, const Vec3& normal, bool isRough = false) -> void {
            if (isFirst)
            {
                startsRough = isRough;
                result.albedo = albedo;
                result.normal = normal;
                isFirst = false;
            }
        };

        for (auto bounce = 0; bounce < scene_.settings.depth;)
        {
            const auto hit = traversal_.closest(bvh_, ray);
            const auto isLast = bounce + 1 == scene_.settings.depth;

            if (const auto distance = mediumDistance(media, sampler); distance < hit.distance)
            {
                const auto point = ray.at(distance);
                const auto color = mediumColor(media, point, sampler);
                describe(color, -ray.direction, true);
                throughput *= color;

                const auto added = isLast ? Vec3{} : lightInVolume(point, media, sampler);
                result.radiance += throughput * added;
                observe({PathEvent::Volume, {}, point, throughput, throughput * added});

                ray = {.origin = point, .direction = uniformDirection(sampler.next2D())};
                density = uniformDensity;
            }
            else if (hit.isMiss())
            {
                const auto color = environmentColor(scene_.environment, ray.direction);
                const auto weight =
                    density ? balance(
                                  *density, environmentDensity(prepared_, ray.origin, ray.direction)
                              )
                            : exactWeight(startsRough, scene_.environment.image.has_value());
                describe(minimum(color, Vec3{1}), {});
                result.radiance += throughput * color * weight;
                observe(
                    {PathEvent::Escape, {}, ray.at(1e4F), throughput, throughput * color * weight}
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
                    continue;
                }

                const auto color =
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
                    describe(minimum(emitted, Vec3{1}), surface.shading.normal);
                    result.radiance += throughput * emitted * weight;
                    observe(
                        {PathEvent::Light,
                         material.kind,
                         surface.point,
                         throughput,
                         throughput * emitted * weight}
                    );
                    break;
                }

                const auto bsdf = Bsdf::from(material, color, surface.isFront);
                const auto out = surface.shading.toLocal(-ray.direction);
                describe(
                    material.kind == MaterialKind::Glass ? Vec3{1} : color,
                    surface.shading.normal,
                    !bsdf.isExact()
                );

                if (!bsdf.isExact() && !isLast)
                {
                    const auto added = lightOnSurface(surface, bsdf, out, media, sampler);
                    result.radiance += throughput * added;
                    observe(
                        {PathEvent::Scatter,
                         material.kind,
                         surface.point,
                         throughput,
                         throughput * added}
                    );
                }
                else
                {
                    observe({PathEvent::Specular, material.kind, surface.point, throughput, {}});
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
                    media = across(surface, direction, media);
                }

                throughput *= sample->weight;
                ray = surface.leave(direction);
                density = sample->isExact ? std::nullopt : std::optional(sample->density);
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
        const CameraRays& camera, Extent size, Sampler& sampler, std::span<Vec4> pixels
    ) const -> void;

private:

    [[nodiscard]] static auto uniformDirection(const Vec2& random) -> Vec3;

    [[nodiscard]] static auto survives(Vec3& throughput, Sampler& sampler) -> bool;

    [[nodiscard]] static auto
    across(const Surface& surface, const Vec3& direction, std::uint32_t media) -> std::uint32_t;

    [[nodiscard]] auto totalDensity(std::uint32_t media) const -> float;

    [[nodiscard]] auto mediumDistance(std::uint32_t media, Sampler& sampler) const -> float;

    [[nodiscard]] auto mediumColor(std::uint32_t media, const Vec3& point, Sampler& sampler) const
        -> Vec3;

    // ! aims again from the start, which is not exactly on the surface. With the direction seen
    // ! from the surface, a lamp close to it would block its own light.
    [[nodiscard]] auto visibility(const Vec3& start, const Vec3& target, std::uint32_t media) const
        -> float;

    [[nodiscard]] auto visibility(Ray ray, float distance, std::uint32_t media) const -> float;

    [[nodiscard]] auto lightInVolume(const Vec3& point, std::uint32_t media, Sampler& sampler) const
        -> Vec3;

    [[nodiscard]] auto lightOnSurface(
        const Surface& surface,
        const Bsdf& bsdf,
        const Vec3& out,
        std::uint32_t media,
        Sampler& sampler
    ) const -> Vec3;

    static constexpr auto roulettePatience = 3;
    static constexpr auto uniformDensity = 1 / (4 * std::numbers::pi_v<float>);

    // ! traceCaustic already counts the lamps that a camera path reaches off a rough surface
    // ! and then through glass or mirrors only.
    [[nodiscard]] auto exactWeight(
        bool startsRough, bool isSampledLight
    ) const -> float
    {
        return startsRough && isSampledLight && !prepared_.causticTargets.empty() ? 0 : 1;
    }

    [[nodiscard]] static auto balance(
        float density, float other
    ) -> float
    {
        const auto ratio = other / density;
        return 1 / (1 + (ratio * ratio));
    }

    const PreparedScene& prepared_;
    const Scene& scene_;
    CpuBvh bvh_;
    Traversal traversal_;
};

} // namespace raytracer

#endif // RAYTRACER_CPU_PATHTRACER_HPP
