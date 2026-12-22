#include "raytracer/App/Options.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Render/DeviceFactory.hpp"

#include <charconv>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>

namespace raytracer
{

namespace
{

template <typename Number>
auto parseNumber(
    std::string_view text, Number smallest
) -> std::optional<Number>
{
    Number value{};
    const auto* const end = std::to_address(text.end());
    const auto [stop, error] = std::from_chars(std::to_address(text.begin()), end, value);

    return error == std::errc{} && stop == end && value >= smallest ? std::optional(value)
                                                                    : std::nullopt;
}

auto parseDevice(
    std::string_view text
) -> std::optional<DeviceKind>
{
    using enum DeviceKind;

    if (text == "auto")
    {
        return Automatic;
    }

    if (text == "cpu")
    {
        return Cpu;
    }

    return text == "gpu" ? std::optional(Gpu) : std::nullopt;
}

template <typename Value>
auto assign(
    Value& target, const std::optional<Value>& value
) -> bool
{
    target = value.value_or(target);
    return value.has_value();
}

template <typename Value>
auto assign(
    std::optional<Value>& target, const std::optional<Value>& value
) -> bool
{
    target = value;
    return value.has_value();
}

} // namespace

auto Options::parse(
    std::span<char*> arguments
) -> Result<Options>
{
    Options options;
    const auto fail = [](std::string_view message,
                         std::string_view detail) -> std::unexpected<Error> {
        return std::unexpected(Error{std::format("{} {}", message, detail)});
    };

    for (auto rest = arguments.subspan(1); !rest.empty(); rest = rest.subspan(1))
    {
        const std::string_view name = rest.front();

        if (name == "--help" || name == "-h")
        {
            options.help = true;
            return options;
        }

        if (name == "--devices")
        {
            options.listDevices = true;
            return options;
        }

        if (name == "--view" || name == "--denoise")
        {
            (name == "--view" ? options.view : options.denoise) = true;
            continue;
        }

        if (!name.starts_with('-'))
        {
            if (!options.scene.empty())
            {
                return fail("Only one scene can be rendered at a time, found", name);
            }

            options.scene = name;
            continue;
        }

        if (rest.size() < 2)
        {
            return fail("Unknown option or missing value:", name);
        }

        rest = rest.subspan(1);
        const std::string_view value = rest.front();
        auto isValid = true;

        if (name == "--output" || name == "-o")
        {
            options.output = value;
            isValid = isSupportedOutput(options.output);
        }
        else if (name == "--device")
        {
            isValid = assign(options.device.kind, parseDevice(value));
        }
        else if (name == "--threads")
        {
            isValid = assign(options.device.threads, parseNumber(value, 1));
        }
        else if (name == "--samples")
        {
            isValid = assign(options.samples, parseNumber(value, 1));
        }
        else if (name == "--width")
        {
            isValid = assign(options.width, parseNumber(value, 1));
        }
        else if (name == "--noise")
        {
            isValid = assign(options.noiseThreshold, parseNumber(value, 0.0F));
        }
        else
        {
            return fail("Unknown option", name);
        }

        if (!isValid)
        {
            return fail(std::format("Invalid value for {}:", name), value);
        }
    }

    if (options.scene.empty())
    {
        return fail("Missing scene file.", "See raytracer --help");
    }

    return options;
}

auto Options::outputOf(
    const std::filesystem::path& file
) const -> std::filesystem::path
{
    return output.empty() ? std::filesystem::path(file.stem()).concat(".png") : output;
}

} // namespace raytracer
