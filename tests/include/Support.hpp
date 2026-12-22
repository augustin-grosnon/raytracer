#ifndef SUPPORT_HPP
#define SUPPORT_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <filesystem>
#include <random>
#include <string>
#include <string_view>

class Random
{
public:

    [[nodiscard]] auto number(float low, float high) -> float;

    [[nodiscard]] auto vector(float low, float high) -> raytracer::Vec3;

    [[nodiscard]] auto ray(float reach) -> raytracer::Ray;

private:

    std::mt19937 engine_{42}; // NOLINT(bugprone-random-generator-seed)
};

[[nodiscard]] auto writeFile(std::string_view name, std::string_view text) -> std::filesystem::path;

[[nodiscard]] auto sceneFrom(std::string_view text) -> raytracer::Scene;

[[nodiscard]] auto errorFrom(std::string_view text) -> std::string;

[[nodiscard]] auto render(raytracer::Scene scene, raytracer::DeviceKind kind)
    -> raytracer::Image<raytracer::Vec3>;

[[nodiscard]] auto averageOf(const raytracer::Image<raytracer::Vec3>& image) -> raytracer::Vec3;

auto expectNear(const raytracer::Vec3& actual, const raytracer::Vec3& expected, float tolerance)
    -> void;

#endif // SUPPORT_HPP
