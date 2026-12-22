#ifndef RAYTRACER_SCENE_LOADING_SETTINGREADER_HPP
#define RAYTRACER_SCENE_LOADING_SETTINGREADER_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <libconfig.h++>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace raytracer
{

using libconfig::Setting;

struct SceneError : std::runtime_error
{
    using std::runtime_error::runtime_error;

    SceneError(const Setting& setting, std::string_view message);
};

auto expectKeys(const Setting& group, std::initializer_list<std::string_view> allowed) -> void;

auto expectList(const Setting& setting) -> void;

[[nodiscard]] auto required(const Setting& group, const char* key) -> const Setting&;

[[nodiscard]] auto toFloat(const Setting& setting) -> float;

[[nodiscard]] auto toText(const Setting& setting) -> std::string;

[[nodiscard]] auto toVector(const Setting& setting) -> Vec3;

[[nodiscard]] auto toPositive(const Setting& setting) -> float;

[[nodiscard]] auto toCount(const Setting& setting) -> int;

[[nodiscard]] auto toFlag(const Setting& setting) -> bool;

[[nodiscard]] auto toAxis(const Setting& setting) -> Vec3;

template <typename T>
auto unwrap(
    const Setting& setting, Result<T> result
) -> T
{
    if (!result)
    {
        throw SceneError(setting, result.error().message);
    }

    return *std::move(result);
}

template <typename Value, typename Read>
auto readOptional(
    const Setting& group, const char* key, Value& value, const Read& read
) -> void
{
    if (group.exists(key))
    {
        value = read(group[key]);
    }
}

template <typename Value, std::size_t Count>
auto choose(
    const Setting& setting, const std::array<std::pair<std::string_view, Value>, Count>& choices
) -> Value
{
    const auto name = toText(setting);
    const auto* const choice =
        std::ranges::find(choices, name, &std::pair<std::string_view, Value>::first);

    if (choice == choices.end())
    {
        throw SceneError(setting, std::format("unknown value \"{}\"", name));
    }

    return choice->second;
}

} // namespace raytracer

#endif // RAYTRACER_SCENE_LOADING_SETTINGREADER_HPP
