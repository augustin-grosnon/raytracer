#include "raytracer/Viewer/PathStory.hpp"

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cstddef>
#include <span>

namespace raytracer
{

namespace
{

auto isSurface(
    const PathVertex& vertex
) -> bool
{
    return vertex.event == PathEvent::Scatter || vertex.event == PathEvent::Specular;
}

// * how a path leaves a surface, once the next place it reaches is known.
auto turnAt(
    const Vec3& previous, std::span<const PathVertex> vertices, std::size_t index
) -> StoryTurn
{
    const auto& vertex = vertices[index];

    for (const auto& next : vertices.subspan(index + 1))
    {
        if (next.check.isMade && next.point == vertex.point)
        {
            continue;
        }

        const auto before = dot(vertex.point - previous, vertex.normal);
        const auto after = dot(next.point - vertex.point, vertex.normal);

        if (before * after > 0)
        {
            return StoryTurn::Through;
        }

        break;
    }

    return vertex.event == PathEvent::Specular ? StoryTurn::Mirror : StoryTurn::Random;
}

} // namespace

auto PathStory::fromCamera(
    const Vec3& eye, const Vec3& film, std::span<const PathVertex> vertices
) -> PathStory
{
    PathStory story;
    auto& [steps, color] = story;
    steps.push_back({.event = StoryEvent::Pixel, .from = eye, .to = film});
    auto previous = film;
    auto isOver = false;

    for (auto index = std::size_t{0}; index < vertices.size(); ++index)
    {
        const auto& vertex = vertices[index];
        StoryStep step{
            .from = previous,
            .to = vertex.point,
            .carried = vertex.throughput,
            .total = color,
        };
        if (isSurface(vertex))
        {
            step.turn = turnAt(previous, vertices, index);
        }

        previous = vertex.point;

        if (vertex.event == PathEvent::Light || vertex.event == PathEvent::Escape)
        {
            const auto isLamp = vertex.event == PathEvent::Light;
            color += vertex.added;
            step.event = isLamp ? StoryEvent::LampReached : StoryEvent::SkyReached;
            step.added = vertex.added;
            step.total = color;

            if (isLamp)
            {
                step.material = vertex.material;
            }

            steps.push_back(step);
            isOver = true;
            break;
        }

        step.event = isSurface(vertex) ? StoryEvent::Hit : StoryEvent::Fog;

        if (isSurface(vertex))
        {
            step.material = vertex.material;
        }

        steps.push_back(step);

        if (vertex.check.isMade)
        {
            color += vertex.added;
            steps.push_back({
                .event = vertex.check.isReached ? StoryEvent::LampSeen : StoryEvent::LampHidden,
                .from = vertex.point,
                .to = vertex.check.target,
                .carried = vertex.throughput,
                .added = vertex.added,
                .total = color,
            });
        }
    }

    if (!isOver)
    {
        steps.push_back(
            {.event = StoryEvent::Stop,
             .from = previous,
             .to = previous,
             .carried = {},
             .total = color}
        );
    }

    return story;
}

auto PathStory::fromLamp(
    std::span<const PathVertex> vertices
) -> PathStory
{
    PathStory story;
    auto previous = vertices.empty() ? Vec3{} : vertices.front().point;

    for (auto index = std::size_t{0}; index < vertices.size(); ++index)
    {
        const auto& vertex = vertices[index];

        if (vertex.check.isMade)
        {
            story.steps.push_back({
                .event = vertex.check.isReached ? StoryEvent::CameraSeen : StoryEvent::CameraHidden,
                .from = vertex.point,
                .to = vertex.check.target,
                .carried = vertex.throughput,
            });
            continue;
        }

        StoryStep step{.from = previous, .to = vertex.point, .carried = vertex.throughput};

        if (isSurface(vertex))
        {
            step.turn = turnAt(previous, vertices, index);
        }

        previous = vertex.point;

        if (vertex.event == PathEvent::Light)
        {
            step.event = StoryEvent::Emission;
        }
        else if (isSurface(vertex))
        {
            step.event = StoryEvent::Hit;
            step.material = vertex.material;
        }
        else
        {
            step.event = StoryEvent::Fog;
        }

        story.steps.push_back(step);
    }

    return story;
}

} // namespace raytracer
