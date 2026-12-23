#include "raytracer/Viewer/Window.hpp"

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Viewer/Theme.hpp"

#include <GL/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <filesystem>
#include <imgui.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto settlingFrames = 3;
constexpr auto longestWait = 0.5;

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
    const std::string& title
)
    : title_(title)
{
    if (glfwInit() == GLFW_FALSE)
    {
        throw std::runtime_error("Cannot start GLFW");
    }

    const auto screen = screenSize();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    handle_ = glfwCreateWindow(
        std::min(1440, screen.width * 9 / 10),
        std::min(860, screen.height * 9 / 10),
        title.c_str(),
        nullptr,
        nullptr
    );

    if (handle_ == nullptr)
    {
        glfwTerminate();
        throw std::runtime_error("Cannot open a window with OpenGL 3.3");
    }

    glfwMakeContextCurrent(handle_);
    glfwSwapInterval(1);
    glfwSetWindowSizeLimits(handle_, 640, 420, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwSetWindowUserPointer(handle_, this);
    glfwSetDropCallback(handle_, [](GLFWwindow* window, int count, const char** paths) -> void {
        if (count > 0)
        {
            static_cast<Window*>(glfwGetWindowUserPointer(window))->dropped_ = *paths;
        }
    });

    glfwSetKeyCallback(
        handle_,
        [](GLFWwindow* window, int /*key*/, int scancode, int action, int modifiers) -> void {
            auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));

            if (action == GLFW_RELEASE)
            {
                self.heldKeys_.erase(scancode);
                return;
            }

            if (action == GLFW_PRESS)
            {
                self.heldKeys_.insert(scancode);
            }

            self.presses_.push_back({
                .key = scancode,
                .isRepeat = action == GLFW_REPEAT,
                .hasCtrl = (modifiers & GLFW_MOD_CONTROL) != 0,
                .hasShift = (modifiers & GLFW_MOD_SHIFT) != 0,
            });
        }
    );

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    auto scale = 1.0F;
    glfwGetWindowContentScale(handle_, &scale, nullptr);
    applyTheme(scale);
    ImGui_ImplGlfw_InitForOpenGL(handle_, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

Window::~Window()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
}

auto Window::beginFrame() -> void
{
    presses_.clear();

    if (awakeFrames_ > 0)
    {
        --awakeFrames_;
        glfwPollEvents();
    }
    else
    {
        glfwWaitEventsTimeout(longestWait);
        awakeFrames_ = settlingFrames;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

auto Window::endFrame() -> void
{
    if (ImGui::IsAnyItemActive() || ImGui::IsAnyMouseDown())
    {
        stayAwake();
    }

    ImGui::Render();
    auto width = 0;
    auto height = 0;
    glfwGetFramebufferSize(handle_, &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(handle_);
}

auto Window::stayAwake() -> void
{
    awakeFrames_ = settlingFrames;
}

auto Window::wake() -> void
{
    glfwPostEmptyEvent();
}

auto Window::setTitle(
    const std::string& title
) -> void
{
    if (title != std::exchange(title_, title))
    {
        glfwSetWindowTitle(handle_, title.c_str());
    }
}

auto Window::close() -> void
{
    glfwSetWindowShouldClose(handle_, GLFW_TRUE);
}

auto Window::hide() -> void
{
    glfwHideWindow(handle_);
    glfwPollEvents();
}

auto Window::isOpen() const -> bool
{
    return glfwWindowShouldClose(handle_) == GLFW_FALSE;
}

auto Window::keyPresses() const -> const std::vector<KeyPress>&
{
    return presses_;
}

auto Window::isDown(
    int key
) const -> bool
{
    return heldKeys_.contains(key);
}

auto Window::release(
    int key
) -> void
{
    heldKeys_.erase(key);
}

auto Window::takeDroppedFile() -> std::optional<std::filesystem::path>
{
    return std::exchange(dropped_, std::nullopt);
}

Texture2D::Texture2D(
    Texture2D&& other
) noexcept
    : id_(std::exchange(other.id_, 0))
    , size_(other.size_)
{
}

auto Texture2D::operator=(
    Texture2D&& other
) noexcept -> Texture2D&
{
    std::swap(id_, other.id_);
    std::swap(size_, other.size_);
    return *this;
}

Texture2D::~Texture2D()
{
    if (id_ != 0)
    {
        glDeleteTextures(1, &id_);
    }
}

auto Texture2D::update(
    const Image<Rgba8>& image
) -> void
{
    if (id_ == 0)
    {
        glGenTextures(1, &id_);
        glBindTexture(GL_TEXTURE_2D, id_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    size_ = image.size;
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        size_.width,
        size_.height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        image.pixels.data()
    );
}

auto Texture2D::id() const -> unsigned
{
    return id_;
}

auto Texture2D::size() const -> Extent
{
    return size_;
}

} // namespace raytracer
