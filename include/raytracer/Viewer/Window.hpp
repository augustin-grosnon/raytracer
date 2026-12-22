#ifndef RAYTRACER_VIEWER_WINDOW_HPP
#define RAYTRACER_VIEWER_WINDOW_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

#include <functional>
#include <string>

struct GLFWwindow;

namespace raytracer
{

class Window
{
public:

    Window(Extent size, const std::string& title);

    Window(const Window&) = delete;

    Window(Window&&) = delete;

    auto operator=(const Window&) -> Window& = delete;

    auto operator=(Window&&) -> Window& = delete;

    ~Window();

    auto onKey(std::function<void(int key)> listener) -> void;

    auto onScroll(std::function<void(float amount)> listener) -> void;

    auto show(const Image<Rgba8>& image) -> void;

    auto waitForEvents(double seconds) -> void;

    auto setTitle(const std::string& title) -> void;

    auto close() -> void;

    [[nodiscard]] auto isOpen() const -> bool;

    [[nodiscard]] auto isHeld(int key) const -> bool;

    [[nodiscard]] auto takeDrag() -> Vec2;

    [[nodiscard]] auto height() const -> int;

private:

    auto draw() -> void;

    GLFWwindow* handle_ = nullptr;
    unsigned texture_ = 0;
    unsigned framebuffer_ = 0;
    Extent imageSize_;
    Vec2 cursor_;
    bool isDragging_ = false;
    std::function<void(int key)> keyListener_;
    std::function<void(float amount)> scrollListener_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WINDOW_HPP
