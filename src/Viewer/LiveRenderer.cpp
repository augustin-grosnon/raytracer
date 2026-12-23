#include "raytracer/Viewer/LiveRenderer.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Denoiser.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/Film.hpp"
#include "raytracer/Render/Parallel.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr auto movingFrame = 1.0 / 30;
constexpr std::chrono::duration<double> stillFrame{0.03};
constexpr auto settleDelay = milliseconds(200);
constexpr auto shortCompilation = milliseconds(150);
constexpr auto smallestScale = 0.12;
constexpr auto longestPause = 0.5;

constexpr auto smoothedSamples = 32.0F;
constexpr auto plainSamples = 128.0F;
constexpr auto samplesWithHistory = 16U;

auto isReady(
    const std::future<LiveRenderer::NewDevice>& device
) -> bool
{
    return device.valid() && device.wait_for(seconds(0)) == std::future_status::ready;
}

} // namespace

LiveRenderer::LiveRenderer(
    const DeviceOptions& options, std::function<void()> onFrame, DeviceMaker makeDevice
)
    : onFrame_(std::move(onFrame))
    , makeDevice_(std::move(makeDevice))
{
    order_.options = options;
    order_.options.longestKernel = 0.012F;
    preparer_ = std::jthread([this](const std::stop_token& stop) -> void { prepare(stop); });
    painter_ = std::jthread([this](const std::stop_token& stop) -> void { render(stop); });
}

LiveRenderer::~LiveRenderer() = default;

auto LiveRenderer::open(
    std::shared_ptr<const Scene> scene
) -> std::uint64_t
{
    const std::scoped_lock lock(mutex_);
    view_.camera = scene->camera;
    view_.settings = scene->settings;
    ++view_.moves;
    view_.file = ++order_.file;
    ++order_.number;
    order_.scene = std::move(scene);
    changed_.notify_all();
    return order_.file;
}

auto LiveRenderer::edit(
    std::shared_ptr<const Scene> scene
) -> void
{
    const std::scoped_lock lock(mutex_);
    ++order_.number;
    order_.scene = std::move(scene);
    changed_.notify_all();
}

auto LiveRenderer::look(
    const Camera& camera
) -> void
{
    const std::scoped_lock lock(mutex_);
    view_.camera = camera;
    ++view_.moves;
    changed_.notify_all();
}

auto LiveRenderer::setQuality(
    const RenderSettings& settings
) -> void
{
    const std::scoped_lock lock(mutex_);
    const auto& old = view_.settings;
    const auto isSame = old.size == settings.size && old.samples == settings.samples &&
                        old.noiseThreshold == settings.noiseThreshold;

    ++(isSame ? view_.displays : view_.restarts);
    view_.settings = settings;
    changed_.notify_all();
}

auto LiveRenderer::setDevice(
    DeviceKind kind
) -> void
{
    const std::scoped_lock lock(mutex_);
    order_.options.kind = kind;
    ++order_.number;
    changed_.notify_all();
}

auto LiveRenderer::takeFrame() -> std::optional<LiveFrame>
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(newFrame_, std::nullopt);
}

auto LiveRenderer::takeScene() -> std::shared_ptr<const PreparedScene>
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(newScene_, nullptr);
}

auto LiveRenderer::device() const -> DeviceState
{
    const std::scoped_lock lock(mutex_);
    return deviceState_;
}

auto LiveRenderer::image() const -> Image<Vec3>
{
    const std::scoped_lock lock(mutex_);
    return image_;
}

auto LiveRenderer::prepare(
    const std::stop_token& stop
) -> void
{
    Order order;
    std::shared_ptr<const PreparedScene> prepared;
    std::future<NewDevice> compiling;
    auto compiled = std::uint64_t{0};

    while (!stop.stop_requested())
    {
        auto isNew = false;

        {
            std::unique_lock lock(mutex_);
            const auto hasOrder = [&] -> bool { return order_.number != order.number; };

            if (compiling.valid())
            {
                changed_.wait_for(lock, stop, milliseconds(20), hasOrder);
            }
            else
            {
                changed_.wait(lock, stop, hasOrder);
            }

            if (stop.stop_requested())
            {
                return;
            }

            isNew = hasOrder();
            order = order_;
        }

        const auto usesGpu = order.options.kind != DeviceKind::Cpu;

        if (isNew)
        {
            prepared = std::make_shared<const PreparedScene>(PreparedScene::from(*order.scene));
            const std::scoped_lock lock(mutex_);
            newScene_ = prepared;
        }

        if (isReady(compiling))
        {
            auto device = compiling.get();

            if (compiled == order.number)
            {
                finish(std::move(device), order);
            }
        }

        // ! a compilation cannot be stopped, and several at once can use all the memory.
        if (usesGpu && !compiling.valid() && compiled != order.number)
        {
            compiled = order.number;
            compiling = std::async(std::launch::async, makeDevice_, prepared, order.options);
            compiling.wait_for(shortCompilation);
        }

        if (isNew && (compiled != order.number || !isReady(compiling)))
        {
            auto spare = order.options;
            spare.kind = DeviceKind::Cpu;

            if (usesGpu && spare.threads == 0)
            {
                spare.threads = std::max(1, hardwareThreads() / 2);
            }

            deliver(makeDevice_(prepared, spare).value(), order, usesGpu);
        }
    }
}

auto LiveRenderer::finish(
    NewDevice device, const Order& order
) -> void
{
    if (device)
    {
        deliver(*std::move(device), order, false);
        return;
    }

    const std::scoped_lock lock(mutex_);
    deviceState_.error = device.error().message;
    deviceState_.isCompiling = false;
}

auto LiveRenderer::deliver(
    std::unique_ptr<Device> device, const Order& order, bool isCompiling
) -> void
{
    const std::scoped_lock lock(mutex_);
    deviceState_ = {.name = device->name(), .error = {}, .isCompiling = isCompiling};
    newStage_ = Stage{.device = std::move(device), .file = order.file, .number = order.number};
    changed_.notify_all();
}

auto LiveRenderer::render(
    const std::stop_token& stop
) -> void
{
    View seen;
    auto isMoving = false;
    Clock::time_point lastMove;

    while (true)
    {
        View view;
        std::optional<Stage> stage;

        {
            std::unique_lock lock(mutex_);
            changed_.wait(lock, stop, [&] -> bool {
                const auto isWorking = isMoving || (renderer_ && !renderer_->isDone());
                return newStage_ || view_.moves != seen.moves || view_.restarts != seen.restarts ||
                       view_.displays != seen.displays || (stage_.device && isWorking);
            });

            if (stop.stop_requested())
            {
                break;
            }

            view = view_;
            stage = std::exchange(newStage_, std::nullopt);
        }

        const auto now = Clock::now();
        const auto isRestarted = view.restarts != seen.restarts;
        const auto isShownAnew = view.displays != seen.displays;

        if (stage || view.moves != seen.moves)
        {
            isMoving = true;
            lastMove = now;
        }

        seen = view;

        try
        {
            if (stage)
            {
                adopt(*std::move(stage));
            }

            if (!stage_.device || stage_.file != view.file)
            {
                isMoving = false;
                renderer_.reset();
                continue;
            }

            if (isMoving && now - lastMove < settleDelay)
            {
                renderMoving(view);
                continue;
            }

            if (isMoving || isRestarted)
            {
                showFiltered(view);
                isMoving = false;
                renderer_ = std::make_unique<Renderer>(*stage_.device, view.settings);
                renderer_->start(view.camera, view.settings.size);
                nextShow_ = now;
            }

            if (renderer_ && !renderer_->isDone())
            {
                renderStill(view);
            }
            else if (renderer_ && isShownAnew)
            {
                showStill(view);
            }
        }
        catch (const std::exception& error)
        {
            isMoving = false;
            renderer_.reset();
            stage_ = {};
            const std::scoped_lock lock(mutex_);
            deviceState_.error = error.what();
        }
    }
}

auto LiveRenderer::adopt(
    Stage stage
) -> void
{
    if (filtered_.valid())
    {
        filtered_.wait();
    }

    if (stage.file != stage_.file)
    {
        history_.forget();
    }
    else if (stage.number != stage_.number)
    {
        history_.fade();
    }

    renderer_.reset();
    stage_ = std::move(stage);
    lastFrame_ = {};
}

auto LiveRenderer::movingSize(
    Extent size
) -> Extent
{
    const auto pixels = static_cast<double>(size.area());

    if (secondsPerPixel_ > 0)
    {
        const auto wanted =
            std::clamp(std::sqrt(movingFrame / (secondsPerPixel_ * pixels)), smallestScale, 1.0);

        if (wanted < scale_ * 0.85 || wanted > scale_ * 1.2)
        {
            scale_ = wanted;
        }
    }

    return {
        .width = std::max(1, static_cast<int>(std::lround(size.width * scale_))),
        .height = std::max(1, static_cast<int>(std::lround(size.height * scale_))),
    };
}

auto LiveRenderer::renderMoving(
    const View& view
) -> void
{
    renderer_.reset();
    const auto size = movingSize(view.settings.size);
    tiles_.resize(Film::tilesIn(size).area());
    std::ranges::iota(tiles_, 0U);
    stage_.device->start(view.camera, size);
    stage_.device->render(tiles_, {.first = frame_++, .count = 1});
    const auto& film = stage_.device->film();

    showFiltered(view);

    const auto& blended = history_.add(film, CameraRays::from(view.camera, size));
    filtered_ = std::async(std::launch::async, [&blended, camera = view.camera] -> Filtered {
        return {.image = denoise(blended), .camera = camera};
    });

    const auto now = Clock::now();

    if (lastFrame_ != Clock::time_point{})
    {
        const auto cost = Seconds(now - lastFrame_).count() / static_cast<double>(size.area());
        secondsPerPixel_ = secondsPerPixel_ > 0 ? std::lerp(secondsPerPixel_, cost, 0.3) : cost;
    }

    lastFrame_ = now;
}

auto LiveRenderer::showFiltered(
    const View& view
) -> void
{
    if (!filtered_.valid())
    {
        return;
    }

    const auto [image, camera] = filtered_.get();
    const auto now = Clock::now();
    const auto pause = Seconds(now - std::exchange(lastShow_, now)).count();
    const auto isFlowing = pause < longestPause;
    const auto known = secondsPerFrame_ > 0 ? secondsPerFrame_ : pause;
    secondsPerFrame_ = isFlowing ? std::lerp(known, pause, 0.15) : 0;

    publish({
        .pixels = toDisplay(image, view.settings.display),
        .camera = camera,
        .file = stage_.file,
        .framesPerSecond = isFlowing ? static_cast<float>(1 / secondsPerFrame_) : 0,
        .isMoving = true,
    });
}

auto LiveRenderer::renderStill(
    const View& view
) -> void
{
    lastFrame_ = {};
    renderer_->advance(stillFrame);

    if (Clock::now() < nextShow_ && !renderer_->isDone())
    {
        return;
    }

    const auto begin = Clock::now();
    showStill(view);
    const auto end = Clock::now();
    nextShow_ = end + std::clamp<Clock::duration>((end - begin) * 4, milliseconds(60), seconds(1));
}

auto LiveRenderer::showStill(
    const View& view
) -> void
{
    const auto& film = stage_.device->film();
    const auto samples = renderer_->samples();
    const auto count = static_cast<float>(samples);
    auto plain = film.average();
    auto shown = plain;

    if (view.settings.denoise || count < plainSamples)
    {
        const auto rays = CameraRays::from(view.camera, view.settings.size);
        auto smooth = denoise(samples < samplesWithHistory ? history_.blend(film, rays) : film);
        const auto share =
            view.settings.denoise
                ? 0.0F
                : std::clamp(
                      (count - smoothedSamples) / (plainSamples - smoothedSamples), 0.0F, 1.0F
                  );

        std::ranges::transform(
            plain.pixels,
            smooth.pixels,
            shown.pixels.begin(),
            [&](const Vec3& a, const Vec3& b) -> Vec3 { return (a * share) + (b * (1 - share)); }
        );
    }

    publish({
        .pixels = toDisplay(shown, view.settings.display),
        .camera = view.camera,
        .file = stage_.file,
        .samples = samples,
        .progress = static_cast<float>(renderer_->progress()),
    });

    const std::scoped_lock lock(mutex_);
    image_ = view.settings.denoise ? std::move(shown) : std::move(plain);
}

auto LiveRenderer::publish(
    LiveFrame frame
) -> void
{
    {
        const std::scoped_lock lock(mutex_);
        newFrame_ = std::move(frame);
    }

    onFrame_();
}

} // namespace raytracer
