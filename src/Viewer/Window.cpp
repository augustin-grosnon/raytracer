#include "raytracer/Viewer/Window.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"

// ! GLEW has to come before GLFW.
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

namespace raytracer
{

namespace
{

auto windowOf(
    GLFWwindow* handle
) -> Window&
{
    return *static_cast<Window*>(glfwGetWindowUserPointer(handle));
}

auto scaleToFit(
    Extent size, Extent available
) -> Extent
{
    const auto scale = std::min(
        static_cast<double>(available.width) / size.width,
        static_cast<double>(available.height) / size.height
    );

    return {
        .width = std::max(1, static_cast<int>(size.width * scale)),
        .height = std::max(1, static_cast<int>(size.height * scale)),
    };
}

auto screenSize() -> Extent
{
    Extent size{.width = 1280, .height = 720};

    if (auto* const monitor = glfwGetPrimaryMonitor(); monitor != nullptr)
    {
        glfwGetMonitorWorkarea(monitor, nullptr, nullptr, &size.width, &size.height);
    }

    return size;
}

} // namespace

Window::Window(
    Extent size, const std::string& title
)
{
    if (glfwInit() == GLFW_FALSE)
    {
        throw std::runtime_error("Cannot start GLFW");
    }

    const auto screen = screenSize();
    const Extent largest{.width = screen.width * 9 / 10, .height = screen.height * 9 / 10};

    if (size.width > largest.width || size.height > largest.height)
    {
        size = scaleToFit(size, largest);
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    handle_ = glfwCreateWindow(size.width, size.height, title.c_str(), nullptr, nullptr);

    if (handle_ == nullptr)
    {
        glfwTerminate();
        throw std::runtime_error("Cannot open a window with OpenGL 3.3");
    }

    glfwMakeContextCurrent(handle_);
    glfwSwapInterval(1);
    glfwSetWindowUserPointer(handle_, this);

    // ! GLEW reports an error on Wayland after loading everything.
    if (const auto result = glewInit(); result != GLEW_OK && result != GLEW_ERROR_NO_GLX_DISPLAY)
    {
        glfwTerminate();
        throw std::runtime_error("Cannot load the OpenGL functions");
    }

    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &framebuffer_);
}

Window::~Window()
{
    glDeleteFramebuffers(1, &framebuffer_);
    glDeleteTextures(1, &texture_);
    glfwTerminate();
}

auto Window::onKey(
    std::function<void(int key)> listener
) -> void
{
    keyListener_ = std::move(listener);

    glfwSetKeyCallback(handle_, [](GLFWwindow* handle, int key, int, int action, int) -> void {
        if (action == GLFW_PRESS)
        {
            windowOf(handle).keyListener_(key);
        }
    });
}

auto Window::onScroll(
    std::function<void(float amount)> listener
) -> void
{
    scrollListener_ = std::move(listener);

    glfwSetScrollCallback(handle_, [](GLFWwindow* handle, double, double amount) -> void {
        windowOf(handle).scrollListener_(static_cast<float>(amount));
    });
}

auto Window::show(
    const Image<Rgba8>& image
) -> void
{
    const auto [width, height] = image.size;

    if (std::exchange(imageSize_, image.size) != image.size)
    {
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr
        );
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer_);
        glFramebufferTexture2D(
            GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0
        );
    }

    glTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data()
    );
    draw();
    glfwPollEvents();
}

auto Window::waitForEvents(
    double seconds
) -> void
{
    glfwWaitEventsTimeout(seconds);
    draw();
}

auto Window::draw() -> void
{
    Extent size;
    glfwGetFramebufferSize(handle_, &size.width, &size.height);

    const auto fitted = scaleToFit(imageSize_, size);
    const auto left = (size.width - fitted.width) / 2;
    const auto bottom = (size.height - fitted.height) / 2;

    glClear(GL_COLOR_BUFFER_BIT);
    glBlitFramebuffer(
        0,
        imageSize_.height,
        imageSize_.width,
        0,
        left,
        bottom,
        left + fitted.width,
        bottom + fitted.height,
        GL_COLOR_BUFFER_BIT,
        GL_LINEAR
    );
    glfwSwapBuffers(handle_);
}

auto Window::setTitle(
    const std::string& title
) -> void
{
    glfwSetWindowTitle(handle_, title.c_str());
}

auto Window::close() -> void
{
    glfwSetWindowShouldClose(handle_, GLFW_TRUE);
}

auto Window::isOpen() const -> bool
{
    return glfwWindowShouldClose(handle_) == GLFW_FALSE;
}

auto Window::isHeld(
    int key
) const -> bool
{
    return glfwGetKey(handle_, key) == GLFW_PRESS;
}

auto Window::takeDrag() -> Vec2
{
    const auto wasDragging = std::exchange(
        isDragging_, glfwGetMouseButton(handle_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS
    );

    if (isDragging_ != wasDragging)
    {
        glfwSetInputMode(
            handle_, GLFW_CURSOR, isDragging_ ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL
        );
    }

    auto x = 0.0;
    auto y = 0.0;
    glfwGetCursorPos(handle_, &x, &y);

    const auto previous =
        std::exchange(cursor_, {.x = static_cast<float>(x), .y = static_cast<float>(y)});

    if (!isDragging_ || !wasDragging)
    {
        return {};
    }

    return {.x = cursor_.x - previous.x, .y = cursor_.y - previous.y};
}

auto Window::height() const -> int
{
    auto height = 0;
    glfwGetWindowSize(handle_, nullptr, &height);
    return std::max(height, 1);
}

} // namespace raytracer
