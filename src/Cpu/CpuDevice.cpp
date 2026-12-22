#include "raytracer/Cpu/CpuDevice.hpp"

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/Parallel.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <utility>

#ifdef __x86_64__
#include <cpuid.h>
#endif

namespace raytracer
{

namespace
{

auto accumulate(
    Vec4& total, const Vec3& value
) -> void
{
    total.x += value.x;
    total.y += value.y;
    total.z += value.z;
    total.w += 1;
}

auto isFinite(
    const Vec3& value
) -> bool
{
    return std::isfinite(value.x + value.y + value.z);
}

} // namespace

CpuDevice::CpuDevice(
    std::shared_ptr<const PreparedScene> scene, int threads, const Traversal& traversal
)
    : scene_(std::move(scene))
    , tracer_(*scene_, traversal)
    , threads_(threads > 0 ? threads : hardwareThreads())
{
}

auto CpuDevice::processorName() -> std::string
{
#ifdef __x86_64__
    std::array<unsigned, 12> words{};

    if (__get_cpuid_max(0x80000000U, nullptr) >= 0x80000004U)
    {
        for (auto part = 0U; part < 3; ++part)
        {
            auto* const word = &words[std::size_t{part} * 4];
            __get_cpuid(0x80000002U + part, word, word + 1, word + 2, word + 3);
        }

        std::array<char, sizeof(words) + 1> text{};
        std::memcpy(text.data(), words.data(), sizeof(words));
        return text.data();
    }
#endif

    return "CPU";
}

auto CpuDevice::name() const -> std::string
{
    return processorName();
}

auto CpuDevice::start(
    const Camera& camera, Extent size
) -> void
{
    film_ = Film(size);
    camera_ = CameraRays::from(camera, size);
    media_ = scene_->mediaAround(camera.position);
}

auto CpuDevice::render(
    std::span<const std::uint32_t> tiles, SampleRange samples
) -> void
{
    parallelFor(tiles.size(), threads_, [&](std::size_t index) -> void {
        renderTile(tiles[index], samples);
    });
}

auto CpuDevice::film() -> const Film&
{
    return film_;
}

auto CpuDevice::renderTile(
    std::uint32_t tile, SampleRange samples
) -> void
{
    const auto columns = static_cast<std::uint32_t>(Film::tilesIn(film_.size).width);
    const auto left = static_cast<int>(tile % columns) * Film::tileSize;
    const auto top = static_cast<int>(tile / columns) * Film::tileSize;
    const auto right = std::min(left + Film::tileSize, film_.size.width);
    const auto bottom = std::min(top + Film::tileSize, film_.size.height);

    for (auto y = top; y < bottom; ++y)
    {
        for (auto x = left; x < right; ++x)
        {
            const auto pixel = static_cast<std::uint32_t>((y * film_.size.width) + x);

            for (auto index = samples.first; index < samples.first + samples.count; ++index)
            {
                Sampler sampler(pixel, index);
                const auto jitter = sampler.next2D();
                const auto lens = sampler.next2D();
                const auto ray = camera_.through(
                    {.x = static_cast<float>(x) + jitter.x, .y = static_cast<float>(y) + jitter.y},
                    lens
                );
                const auto path = tracer_.trace(ray, media_, sampler);

                if (!isFinite(path.radiance))
                {
                    continue;
                }

                accumulate(film_.color[pixel], path.radiance);
                accumulate(film_.albedo[pixel], path.albedo);
                accumulate(film_.normal[pixel], path.normal);

                if (index % 2 == 0)
                {
                    accumulate(film_.evenColor[pixel], path.radiance);
                }
            }
        }
    }
}

} // namespace raytracer
