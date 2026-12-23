#include "raytracer/Viewer/Thumbnails.hpp"

#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Render/Denoiser.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Viewer/Window.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <numeric>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto samples = 24U;
constexpr auto threads = 2;

auto draw(
    const std::filesystem::path& path
) -> Image<Rgba8>
{
    auto loaded = loadScene(path);

    if (!loaded)
    {
        return {};
    }

    const auto camera = loaded->scene.camera;
    const auto display = loaded->scene.settings.display;
    const auto device = createDevice(
        std::make_shared<const PreparedScene>(PreparedScene::from(std::move(loaded->scene))),
        {.kind = DeviceKind::Cpu, .threads = threads}
    );

    if (!device)
    {
        return {};
    }

    std::vector<std::uint32_t> tiles(Film::tilesIn(Thumbnails::size).area());
    std::ranges::iota(tiles, 0U);
    (*device)->start(camera, Thumbnails::size);
    (*device)->render(tiles, {.first = 0, .count = samples});
    return toDisplay(denoise((*device)->film()), display);
}

} // namespace

Thumbnails::Thumbnails()
    : worker_([this](const std::stop_token& stop) -> void { work(stop); })
{
}

auto Thumbnails::find(
    const std::filesystem::path& scene
) -> const Texture2D*
{
    if (const auto known = textures_.find(scene); known != textures_.end())
    {
        return &known->second;
    }

    const std::scoped_lock lock(mutex_);

    if (const auto known = finished_.find(scene); known != finished_.end())
    {
        const auto image = std::move(known->second);
        finished_.erase(known);
        auto& texture = textures_[scene];

        if (!image.pixels.empty())
        {
            texture.update(image);
        }

        return &texture;
    }

    if (!std::ranges::contains(queue_, scene))
    {
        queue_.push_back(scene);
        changed_.notify_all();
    }

    return nullptr;
}

auto Thumbnails::forget(
    const std::filesystem::path& scene
) -> void
{
    textures_.erase(scene);
}

auto Thumbnails::setPaused(
    bool isPaused
) -> void
{
    const std::scoped_lock lock(mutex_);

    if (std::exchange(isPaused_, isPaused) != isPaused)
    {
        changed_.notify_all();
    }
}

auto Thumbnails::work(
    const std::stop_token& stop
) -> void
{
    while (true)
    {
        std::filesystem::path scene;

        {
            std::unique_lock lock(mutex_);
            changed_.wait(lock, stop, [&] -> bool { return !queue_.empty() && !isPaused_; });

            if (stop.stop_requested())
            {
                return;
            }

            scene = queue_.front();
        }

        auto image = draw(scene);

        {
            const std::scoped_lock lock(mutex_);
            finished_.insert_or_assign(scene, std::move(image));
            std::erase(queue_, scene);
        }

        Window::wake();
    }
}

} // namespace raytracer
