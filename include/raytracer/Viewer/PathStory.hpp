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

struct StoryStep
{
    StoryEvent event = StoryEvent::Pixel;
    Vec3 from;
    Vec3 to;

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

    [[nodiscard]] static auto
    fromCamera(const Vec3& eye, const Vec3& film, std::span<const PathVertex> vertices)
        -> PathStory;

    [[nodiscard]] static auto fromLamp(std::span<const PathVertex> vertices) -> PathStory;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_PATHSTORY_HPP
