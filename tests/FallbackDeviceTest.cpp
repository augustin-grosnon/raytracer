#include "raytracer/Render/FallbackDevice.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/Camera.hpp"

#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

using raytracer::Film;

namespace
{

class FakeDevice final : public raytracer::Device
{
public:

    explicit FakeDevice(
        int passesBeforeFailure
    )
        : remaining_(passesBeforeFailure)
    {
    }

    [[nodiscard]] auto name() const -> std::string override
    {
        return "fake";
    }

    auto start(
        const raytracer::Camera& /*camera*/, raytracer::Extent size
    ) -> void override
    {
        film_ = Film(size);
    }

    auto render(
        std::span<const std::uint32_t> tiles, raytracer::SampleRange samples
    ) -> void override
    {
        if (remaining_-- == 0)
        {
            throw std::runtime_error("lost");
        }

        for (const auto tile : tiles)
        {
            film_.color[tile].w += static_cast<float>(samples.count);
        }
    }

    [[nodiscard]] auto film() -> const Film& override
    {
        return film_;
    }

private:

    Film film_;
    int remaining_;
};

} // namespace

TEST(
    FallbackDeviceTest, ReplaysEveryPassOnTheSpareDevice
)
{
    raytracer::FallbackDevice device(
        std::make_unique<FakeDevice>(2),
        [] -> std::unique_ptr<raytracer::Device> { return std::make_unique<FakeDevice>(100); }
    );
    device.start({}, {.width = 2, .height = 1});
    EXPECT_EQ(device.name(), "fake");

    const std::vector<std::uint32_t> both{0, 1};
    device.render(both, {.first = 0, .count = 4});
    device.render(both, {.first = 4, .count = 4});
    device.render(std::span(both).first(1), {.first = 8, .count = 8});
    device.render(std::span(both).first(1), {.first = 16, .count = 1});

    EXPECT_FLOAT_EQ(device.film().color[0].w, 17);
    EXPECT_FLOAT_EQ(device.film().color[1].w, 8);
    EXPECT_NE(device.name(), "fake");
}

TEST(
    FallbackDeviceTest, ReportsTheFailureOfTheSpareDevice
)
{
    raytracer::FallbackDevice device(
        std::make_unique<FakeDevice>(0),
        [] -> std::unique_ptr<raytracer::Device> { return std::make_unique<FakeDevice>(1); }
    );
    device.start({}, {.width = 1, .height = 1});

    const std::vector<std::uint32_t> tiles{0};
    device.render(tiles, {.first = 0, .count = 1});
    EXPECT_THROW(device.render(tiles, {.first = 1, .count = 1}), std::runtime_error);
}
