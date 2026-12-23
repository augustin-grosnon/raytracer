#ifndef RAYTRACER_VIEWER_WIDGETS_HPP
#define RAYTRACER_VIEWER_WIDGETS_HPP

#include "raytracer/Math/Vec3.hpp"

#include <cstdint>
#include <imgui.h>
#include <span>
#include <string_view>

namespace raytracer
{

enum class Icon : std::uint8_t
{
    Scenes,
    Camera,
    Light,
    Material,
    Render,
    Paths,
    Keys,
    Back,
    Next,
    Play,
    Pause,
    Again,
    Save,
    Undo,
    Redo,
    Sphere,
    Box,
    Cylinder,
    Cone,
    Torus,
    Menger,
    Sierpinski,
    Tanglecube,
    Moebius,
    Waves,
    Lamp
};

struct SliderRange
{
    float low = 0;
    float high = 1;
    const char* format = "%.2f";
    bool isLogarithmic = false;
};

auto drawIcon(ImDrawList& canvas, Icon icon, ImVec2 center, float size, ImU32 color) -> void;

auto pageTitle(std::string_view text) -> void;

auto groupTitle(std::string_view text) -> void;

auto mutedText(std::string_view text) -> void;

auto tooltip(std::string_view text) -> void;

auto slider(const char* label, float& value, const SliderRange& range) -> bool;

auto slider(const char* label, int& value, const SliderRange& range) -> bool;

auto toggle(const char* label, bool& value) -> bool;

auto choice(const char* id, std::span<const char* const> names, int& index, int columns = 0)
    -> bool;

auto colorField(const char* label, Vec3& color) -> bool;

auto button(const char* label, float width = 0) -> bool;

auto iconButton(const char* id, Icon icon, const char* hint, bool isOn = false) -> bool;

[[nodiscard]] auto screenColor(const Vec3& color, float opacity = 1) -> ImU32;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WIDGETS_HPP
