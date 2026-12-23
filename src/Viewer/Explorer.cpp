#include "raytracer/Viewer/Explorer.hpp"

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Parallel.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Viewer/PathStory.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr Vec2 middleOfLens{.x = 0, .y = 0};

} // namespace

Explorer::Explorer(
    std::shared_ptr<const PreparedScene> scene
)
    : scene_(std::move(scene))
    , tracer_(*scene_, supportedTraversals().front(), false)
{
}

auto Explorer::scene() const -> const PreparedScene&
{
    return *scene_;
}

auto Explorer::look(
    const Camera& camera, Extent size, const Vec2& pixel
) const -> std::optional<Surface>
{
    return tracer_.look(CameraRays::from(camera, size).through(pixel, middleOfLens));
}

auto Explorer::materialMap(
    const Camera& camera, Extent size
) const -> Image<std::int32_t>
{
    Image<std::int32_t> map(size);
    const auto rays = CameraRays::from(camera, size);

    parallelFor(
        static_cast<std::size_t>(size.height), hardwareThreads(), [&](std::size_t row) -> void {
            const auto y = static_cast<int>(row);

            for (auto x = 0; x < size.width; ++x)
            {
                const auto surface = tracer_.look(rays.through(
                    {.x = static_cast<float>(x) + 0.5F, .y = static_cast<float>(y) + 0.5F},
                    middleOfLens
                ));
                map[x, y] = surface ? static_cast<std::int32_t>(surface->material) : none;
            }
        }
    );

    return map;
}

auto Explorer::isHidden(
    const Vec3& point, const Vec3& from
) const -> bool
{
    const auto toPoint = point - from;
    const auto distance = length(toPoint);
    const auto surface = tracer_.look({.origin = from, .direction = toPoint / distance});
    return surface && length(surface->point - from) < distance * 0.995F;
}

auto Explorer::cameraPath(
    const Camera& camera, Extent size, const Vec2& pixel, float filmShare, std::uint32_t sample
) const -> PathStory
{
    const auto rays = CameraRays::from(camera, size);
    const auto index =
        (static_cast<std::uint32_t>(pixel.y) * static_cast<std::uint32_t>(size.width)) +
        static_cast<std::uint32_t>(pixel.x);
    Sampler sampler(index, sample);
    const auto jitter = sampler.next2D();
    const auto lens = sampler.next2D();
    const auto ray = rays.through(
        {.x = std::floor(pixel.x) + jitter.x, .y = std::floor(pixel.y) + jitter.y}, lens
    );
    std::vector<PathVertex> vertices;

    static_cast<void>(tracer_.trace(
        ray, scene_->mediaAround(camera.start()), sampler, [&](const PathVertex& vertex) -> void {
            vertices.push_back(vertex);
        }
    ));

    const auto toFocus = rays.corner + (rays.stepX * (std::floor(pixel.x) + jitter.x)) +
                         (rays.stepY * (std::floor(pixel.y) + jitter.y));
    return PathStory::fromCamera(rays.origin, rays.origin + (toFocus * filmShare), vertices);
}

auto Explorer::lampPaths(
    const Camera& camera, Extent size, std::uint32_t first, std::size_t count
) const -> std::vector<PathStory>
{
    std::vector<PathStory> stories;

    if (scene_->causticTargets.empty())
    {
        return stories;
    }

    constexpr auto mostTries = 40U;
    const auto rays = CameraRays::from(camera, size);
    std::vector<Vec4> pixels(size.area());

    for (auto path = first; stories.size() < count && path < first + (count * mostTries); ++path)
    {
        std::vector<PathVertex> vertices;
        auto isSeen = false;
        Sampler sampler(path, 0);

        tracer_.traceCaustic(rays, size, sampler, pixels, [&](const PathVertex& vertex) -> void {
            vertices.push_back(vertex);
            isSeen |= vertex.check.isReached;
        });

        if (isSeen)
        {
            stories.push_back(PathStory::fromLamp(vertices));
        }
    }

    return stories;
}

} // namespace raytracer
