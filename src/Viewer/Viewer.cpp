#include "raytracer/Viewer/Viewer.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/ImageFile.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneLoader.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/Window.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;
using FileTime = std::filesystem::file_time_type;

constexpr auto smallestPreview = 8;
constexpr Seconds previewFrame{0.025};
constexpr Seconds stillFrame{0.05};
constexpr Seconds previewDelay{0.15};
constexpr Seconds reloadDelay{0.5};
constexpr Seconds noticeDuration{2};

auto latestChange(
    const std::vector<std::filesystem::path>& files
) -> FileTime
{
    auto latest = FileTime::min();

    for (const auto& file : files)
    {
        std::error_code error;

        if (const auto time = std::filesystem::last_write_time(file, error); !error)
        {
            latest = std::max(latest, time);
        }
    }

    return latest;
}

class Viewer
{
public:

    Viewer(
        ViewRequest request, LoadedScene loaded
    )
        : request_(std::move(request))
        , window_(loaded.scene.settings.size, scene().stem().string())
        , camera_(loaded.scene.camera)
    {
        window_.onScroll([this](float amount) -> void { speed_ *= std::pow(1.2F, amount); });
        window_.onKey([this](int key) -> void { press(key); });

        if (const auto opened = open(std::move(loaded)); !opened)
        {
            error_ = opened.error();
        }
    }

    [[nodiscard]] auto run() -> Result<void>
    {
        if (error_)
        {
            return std::unexpected(*error_);
        }

        restart();

        for (auto previous = Clock::now(); window_.isOpen();)
        {
            const auto now = Clock::now();
            reloadIfChanged(now);
            navigate(now, now - previous);
            previous = now;
            drawFrame();
        }

        return {};
    }

private:

    auto open(
        LoadedScene loaded
    ) -> Result<void>
    {
        const auto settings = loaded.scene.settings;
        const auto camera = loaded.scene.camera;
        auto device = createDevice(
            std::make_shared<const PreparedScene>(PreparedScene::from(std::move(loaded.scene))),
            request_.device
        );

        if (!device)
        {
            return std::unexpected(device.error());
        }

        files_ = std::move(loaded.files);
        lastChange_ = latestChange(files_);
        settings_ = settings;
        sceneCamera_ = camera;
        speed_ = length(camera.target - camera.position) / 2;
        device_ = *std::move(device);
        renderer_ = std::make_unique<Renderer>(*device_, settings_);
        return {};
    }

    auto press(
        int key
    ) -> void
    {
        if (key == GLFW_KEY_ESCAPE)
        {
            window_.close();
        }
        else if (key == GLFW_KEY_R)
        {
            camera_ = FlyCamera(sceneCamera_);
            hasMoved_ = false;
            restart();
        }
        else if (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT)
        {
            const auto count = request_.scenes.files.size();
            const auto step = key == GLFW_KEY_RIGHT ? 1 : count - 1;
            request_.scenes.current = (request_.scenes.current + step) % count;
            hasMoved_ = false;
            load();
        }
        else if (key == GLFW_KEY_P)
        {
            const auto output = request_.outputOf(scene());
            const auto saved = saveImage(renderer_->image(), settings_.display, output);
            notify(saved ? "Saved " + output.string() : saved.error().message);
        }
    }

    auto notify(
        const std::string& notice
    ) -> void
    {
        std::println(stderr, "{}", notice);
        notice_ = notice;
        noticeEnd_ = Clock::now() + std::chrono::duration_cast<Clock::duration>(noticeDuration);
    }

    auto restart() -> void
    {
        previewScale_ = 1;
        renderer_->start(camera_.camera(), settings_.size);
        isStale_ = true;
    }

    auto reloadIfChanged(
        Clock::time_point now
    ) -> void
    {
        if (now - lastReloadCheck_ < reloadDelay)
        {
            return;
        }

        lastReloadCheck_ = now;

        if (const auto change = latestChange(files_); change != lastChange_)
        {
            lastChange_ = change;
            load();
        }
    }

    auto load() -> void
    {
        window_.setTitle(scene().stem().string());
        auto loaded = loadScene(scene());

        if (!loaded)
        {
            if (!std::ranges::contains(files_, scene()))
            {
                files_ = {scene()};
                lastChange_ = latestChange(files_);
            }

            notify(loaded.error().message);
            return;
        }

        request_.applyOverrides(loaded->scene.settings);

        if (const auto opened = open(*std::move(loaded)); !opened)
        {
            notify(opened.error().message);
            return;
        }

        if (!hasMoved_)
        {
            camera_ = FlyCamera(sceneCamera_);
        }

        restart();
    }

    auto navigate(
        Clock::time_point now, Seconds elapsed
    ) -> void
    {
        const auto axis = [&](int forward, int backward) -> float {
            return static_cast<float>(window_.isHeld(forward)) -
                   static_cast<float>(window_.isHeld(backward));
        };

        const auto drag = window_.takeDrag();
        const Vec3 step{
            axis(GLFW_KEY_D, GLFW_KEY_A),
            axis(GLFW_KEY_SPACE, GLFW_KEY_LEFT_CONTROL),
            axis(GLFW_KEY_W, GLFW_KEY_S),
        };

        if (drag.x == 0 && drag.y == 0 && step == Vec3{})
        {
            if (previewScale_ > 1 && now - lastMove_ > previewDelay)
            {
                restart();
            }

            return;
        }

        const auto degrees = camera_.camera().fieldOfView / static_cast<float>(window_.height());
        camera_.turn(drag.x * degrees, -drag.y * degrees);
        camera_.move(step * (speed_ * static_cast<float>(elapsed.count())));
        lastMove_ = now;
        hasMoved_ = true;
        startPreview();
    }

    auto startPreview() -> void
    {
        const auto affordable = renderer_->samplesPerSecond() * previewFrame.count();
        const auto pixels = static_cast<double>(settings_.size.area());

        previewScale_ = 2;

        while (previewScale_ < smallestPreview &&
               pixels / (previewScale_ * previewScale_) > affordable)
        {
            previewScale_ *= 2;
        }

        renderer_->start(
            camera_.camera(),
            {
                .width = std::max(1, settings_.size.width / previewScale_),
                .height = std::max(1, settings_.size.height / previewScale_),
            }
        );
        isStale_ = true;
    }

    auto drawFrame() -> void
    {
        window_.setTitle(title());

        if (renderer_->isDone() && !isStale_)
        {
            window_.waitForEvents(reloadDelay.count());
            return;
        }

        renderer_->advance(previewScale_ > 1 ? previewFrame : stillFrame);
        isStale_ = !renderer_->isDone();
        window_.show(toDisplay(renderer_->image(), settings_.display));
    }

    [[nodiscard]] auto scene() const -> const std::filesystem::path&
    {
        return request_.scenes.files[request_.scenes.current];
    }

    [[nodiscard]] auto title() const -> std::string
    {
        if (Clock::now() < noticeEnd_)
        {
            return notice_;
        }

        return std::format(
            "{} | {} / {} samples | {}",
            scene().stem().string(),
            renderer_->samples(),
            settings_.samples,
            device_->name()
        );
    }

    ViewRequest request_;
    Window window_;
    FlyCamera camera_;
    std::optional<Error> error_;
    RenderSettings settings_;
    Camera sceneCamera_;
    std::unique_ptr<Device> device_;
    std::unique_ptr<Renderer> renderer_;
    std::vector<std::filesystem::path> files_;
    FileTime lastChange_ = FileTime::min();
    Clock::time_point lastReloadCheck_;
    Clock::time_point lastMove_;
    Clock::time_point noticeEnd_;
    std::string notice_;
    float speed_ = 1;
    int previewScale_ = 1;
    bool hasMoved_ = false;
    bool isStale_ = true;
};

} // namespace

auto view(
    const ViewRequest& request
) -> Result<void>
{
    auto loaded = loadScene(request.scenes.files[request.scenes.current]);

    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }

    request.applyOverrides(loaded->scene.settings);
    return Viewer(request, *std::move(loaded)).run();
}

} // namespace raytracer
