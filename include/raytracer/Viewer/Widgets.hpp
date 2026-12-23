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
    Back,
    Next,
    Play,
    Pause,
    Again,
    Save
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

// * a lens that slides on a rail. A double click lets the user type the value.
auto slider(const char* label, float& value, const SliderRange& range) -> bool;

auto slider(const char* label, int& value, const SliderRange& range) -> bool;

auto toggle(const char* label, bool& value) -> bool;

// * equal buttons on one line, or on several lines of the same number of columns.
auto choice(const char* id, std::span<const char* const> names, int& index, int columns = 0)
    -> bool;

auto colorField(const char* label, Vec3& color) -> bool;

auto button(const char* label, float width = 0) -> bool;

auto iconButton(const char* id, Icon icon, const char* hint, bool isOn = false) -> bool;

// * a linear color as the screen shows it.
[[nodiscard]] auto screenColor(const Vec3& color, float opacity = 1) -> ImU32;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WIDGETS_HPP
