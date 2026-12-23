#include "raytracer/Viewer/KeyMap.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>

namespace raytracer
{

namespace
{

constexpr std::array<std::string_view, actionCount> names{
    "forward",
    "backward",
    "left",
    "right",
    "up",
    "down",
    "faster",
    "resetCamera",
    "previous",
    "next",
    "hidePanel",
    "saveImage",
    "undo",
    "duplicate",
    "delete",
};

} // namespace

KeyMap::KeyMap(
    const Keys& keys
)
    : keys_(keys)
{
}

auto KeyMap::keyOf(
    Action action
) const -> int
{
    return keys_.at(static_cast<std::size_t>(action));
}

auto KeyMap::bind(
    Action action, int key
) -> void
{
    const auto old = keyOf(action);

    for (auto index = std::size_t{0}; index < keys_.size(); ++index)
    {
        if (keys_[index] == key && needsCtrl(static_cast<Action>(index)) == needsCtrl(action))
        {
            keys_[index] = old;
        }
    }

    keys_.at(static_cast<std::size_t>(action)) = key;
}

auto KeyMap::changesFrom(
    const KeyMap& usual
) const -> std::string
{
    std::string result;

    for (const auto& [name, key, old] : std::views::zip(names, keys_, usual.keys_))
    {
        if (key != old)
        {
            std::format_to(std::back_inserter(result), "{} {}\n", name, key);
        }
    }

    return result;
}

auto KeyMap::read(
    std::string_view text
) -> void
{
    for (const auto part : std::views::split(text, '\n'))
    {
        const std::string_view line(part);
        const auto space = line.find(' ');
        const auto* const name = std::ranges::find(names, line.substr(0, space));

        if (space == std::string_view::npos || name == names.end())
        {
            continue;
        }

        const auto number = line.substr(space + 1);
        auto key = 0;
        const auto [_, error] =
            std::from_chars(std::to_address(number.begin()), std::to_address(number.end()), key);

        if (error == std::errc{} && key > 0)
        {
            bind(static_cast<Action>(name - names.begin()), key);
        }
    }
}

} // namespace raytracer
