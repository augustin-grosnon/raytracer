#ifndef RAYTRACER_VIEWER_LIVERENDERER_HPP
#define RAYTRACER_VIEWER_LIVERENDERER_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Device.hpp"
#include "raytracer/Render/DeviceFactory.hpp"
#include "raytracer/Render/History.hpp"
#include "raytracer/Render/Renderer.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace raytracer
{

struct LiveFrame
{
    Image<Rgba8> pixels;
    Camera camera;
    std::uint64_t file = 0;
    std::uint32_t samples = 0;
    float progress = 0;
    float framesPerSecond = 0;
    bool isMoving = false;
};

struct DeviceState
{
    std::string name;
    std::string error;
    bool isCompiling = false;
};

class LiveRenderer
{
public:

    using NewDevice = Result<std::unique_ptr<Device>>;
    using DeviceMaker =
        std::function<NewDevice(std::shared_ptr<const PreparedScene>, const DeviceOptions&)>;

    LiveRenderer(
        const DeviceOptions& options,
        std::function<void()> onFrame,
        DeviceMaker makeDevice = createDevice
    );

    LiveRenderer(const LiveRenderer&) = delete;

    LiveRenderer(LiveRenderer&&) = delete;

    auto operator=(const LiveRenderer&) -> LiveRenderer& = delete;

    auto operator=(LiveRenderer&&) -> LiveRenderer& = delete;

    ~LiveRenderer();

    auto open(std::shared_ptr<const Scene> scene) -> std::uint64_t;

    auto edit(std::shared_ptr<const Scene> scene) -> void;

    auto look(const Camera& camera) -> void;

    auto setQuality(const RenderSettings& settings) -> void;

    auto setDevice(DeviceKind kind) -> void;

    [[nodiscard]] auto takeFrame() -> std::optional<LiveFrame>;

    [[nodiscard]] auto takeScene() -> std::shared_ptr<const PreparedScene>;

    [[nodiscard]] auto device() const -> DeviceState;

    [[nodiscard]] auto image() const -> Image<Vec3>;

private:

    using Clock = std::chrono::steady_clock;
    using Seconds = std::chrono::duration<double>;

    struct Order
    {
        std::shared_ptr<const Scene> scene;
        DeviceOptions options;
        std::uint64_t file = 0;
        std::uint64_t number = 0;
    };

    struct Stage
    {
        std::shared_ptr<Device> device;
        std::uint64_t file = 0;
        std::uint64_t number = 0;
    };

    struct View
    {
        Camera camera;
        RenderSettings settings;
        std::uint64_t file = 0;
        std::uint64_t moves = 0;
        std::uint64_t restarts = 0;
        std::uint64_t displays = 0;
    };

    struct Filtered
    {
        Image<Vec3> image;
        Camera camera;
    };

    auto prepare(const std::stop_token& stop) -> void;

    auto finish(NewDevice device, const Order& order) -> void;

    auto deliver(std::unique_ptr<Device> device, const Order& order, bool isCompiling) -> void;

    auto render(const std::stop_token& stop) -> void;

    auto adopt(Stage stage) -> void;

    auto renderMoving(const View& view) -> void;

    auto renderStill(const View& view) -> void;

    auto showFiltered(const View& view) -> void;

    auto showStill(const View& view) -> void;

    auto publish(LiveFrame frame) -> void;

    [[nodiscard]] auto movingSize(Extent size) -> Extent;

    std::function<void()> onFrame_;
    DeviceMaker makeDevice_;

    mutable std::mutex mutex_;
    std::condition_variable_any changed_;
    Order order_;
    View view_;
    std::optional<Stage> newStage_;
    std::optional<LiveFrame> newFrame_;
    std::shared_ptr<const PreparedScene> newScene_;
    DeviceState deviceState_;
    Image<Vec3> image_;

    // * the members from here to the threads belong to the render thread.
    Stage stage_;
    std::unique_ptr<Renderer> renderer_;
    History history_;
    std::future<Filtered> filtered_;
    std::vector<std::uint32_t> tiles_;
    std::uint32_t frame_ = 0;
    double scale_ = 0.35;
    double secondsPerPixel_ = 0;
    double secondsPerFrame_ = 0;
    Clock::time_point lastFrame_;
    Clock::time_point lastShow_;
    Clock::time_point nextShow_;

    std::jthread preparer_;
    std::jthread painter_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_LIVERENDERER_HPP
