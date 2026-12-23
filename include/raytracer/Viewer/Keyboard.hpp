#ifndef RAYTRACER_VIEWER_KEYBOARD_HPP
#define RAYTRACER_VIEWER_KEYBOARD_HPP

#include "raytracer/Viewer/KeyMap.hpp"

#include <string>

namespace raytracer
{

// ! these need an open window.

// * moving uses the places of W A S D, the other letters follow the layout.
[[nodiscard]] auto usualKeys() -> KeyMap;

[[nodiscard]] auto savedKeys() -> KeyMap;

auto saveKeys(const KeyMap& keys) -> bool;

[[nodiscard]] auto keyName(int key) -> std::string;

[[nodiscard]] auto keysOf(const KeyMap& keys, Action action) -> std::string;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_KEYBOARD_HPP
