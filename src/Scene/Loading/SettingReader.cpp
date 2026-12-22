#include "raytracer/Scene/Loading/SettingReader.hpp"

#include "raytracer/Math/Vec3.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <initializer_list>
#include <libconfig.h++>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace raytracer
{

SceneError::SceneError(
    const Setting& setting, std::string_view message
)
    : std::runtime_error(
          std::format(
              "{}:{}: {}",
              setting.getSourceFile() == nullptr ? "scene" : setting.getSourceFile(),
              setting.getSourceLine(),
              message
          )
      )
{
}

auto expectKeys(
    const Setting& group, std::initializer_list<std::string_view> allowed
) -> void
{
    if (!group.isGroup())
    {
        throw SceneError(group, "expected a group between braces");
    }

    for (const auto& child : group)
    {
        if (!std::ranges::contains(allowed, std::string_view(child.getName())))
        {
            throw SceneError(child, std::format("unknown setting \"{}\"", child.getName()));
        }
    }
}

auto expectList(
    const Setting& setting
) -> void
{
    if (!setting.isList() && !setting.isArray())
    {
        throw SceneError(setting, "expected a list between parentheses");
    }
}

auto required(
    const Setting& group, const char* key
) -> const Setting&
{
    if (!group.exists(key))
    {
        throw SceneError(group, std::format("missing setting \"{}\"", key));
    }

    return group[key];
}

auto toFloat(
    const Setting& setting
) -> float
{
    if (!setting.isNumber())
    {
        throw SceneError(setting, "expected a number");
    }

    return setting;
}

auto toText(
    const Setting& setting
) -> std::string
{
    if (setting.getType() != Setting::TypeString)
    {
        throw SceneError(setting, "expected text between quotes");
    }

    return setting;
}

auto toVector(
    const Setting& setting
) -> Vec3
{
    if (!setting.isAggregate() || setting.isGroup() || setting.getLength() != 3)
    {
        throw SceneError(setting, "expected three numbers, like [0.0, 1.0, 0.0]");
    }

    return {toFloat(setting[0]), toFloat(setting[1]), toFloat(setting[2])};
}

auto toPositive(
    const Setting& setting
) -> float
{
    const auto value = toFloat(setting);

    if (!(value > 0))
    {
        throw SceneError(setting, "expected a number above 0");
    }

    return value;
}

auto toCount(
    const Setting& setting
) -> int
{
    if (setting.getType() != Setting::TypeInt || static_cast<int>(setting) < 1)
    {
        throw SceneError(setting, "expected a whole number above 0");
    }

    return setting;
}

auto toFlag(
    const Setting& setting
) -> bool
{
    if (setting.getType() != Setting::TypeBoolean)
    {
        throw SceneError(setting, "expected true or false");
    }

    return setting;
}

auto toAxis(
    const Setting& setting
) -> Vec3
{
    static constexpr std::array axes{
        std::pair{std::string_view("x"), Vec3{1, 0, 0}},
        std::pair{std::string_view("y"), Vec3{0, 1, 0}},
        std::pair{std::string_view("z"), Vec3{0, 0, 1}},
    };

    return setting.getType() == Setting::TypeString ? choose(setting, axes) : toVector(setting);
}

} // namespace raytracer
