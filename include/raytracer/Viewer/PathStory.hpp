#ifndef RAYTRACER_VIEWER_PATHSTORY_HPP
#define RAYTRACER_VIEWER_PATHSTORY_HPP

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace raytracer
{

enum class StoryEvent : std::uint8_t
{
    Pixel,
    Hit,
    Fog,
    LampSeen,
    LampHidden,
    LampReached,
    SkyReached,
    Stop,
    Emission,
    CameraSeen,
    CameraHidden
};

enum class StoryTurn : std::uint8_t
{
    Random,
    Mirror,
    Through
};

// * one thing that happens to a path, and the line to draw for it.
struct StoryStep
{
    StoryEvent event = StoryEvent::Pixel;
    Vec3 from;
    Vec3 to;

    // * the share of each color that the path keeps on this line.
    Vec3 carried{1};
    Vec3 added;
    Vec3 total;
    std::optional<std::uint32_t> material;
    StoryTurn turn = StoryTurn::Random;
};

struct PathStory
{
    std::vector<StoryStep> steps;
    Vec3 color;

    // * a path that starts from the eye and goes through a pixel of the film.
    [[nodiscard]] static auto
    fromCamera(const Vec3& eye, const Vec3& film, std::span<const PathVertex> vertices)
        -> PathStory;

    // * a path that starts from a lamp and looks for the camera.
    [[nodiscard]] static auto fromLamp(std::span<const PathVertex> vertices) -> PathStory;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_PATHSTORY_HPP
