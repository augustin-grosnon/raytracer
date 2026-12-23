#ifndef RAYTRACER_VIEWER_WINDOW_HPP
#define RAYTRACER_VIEWER_WINDOW_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct GLFWwindow;

namespace raytracer
{

struct KeyPress
{
    int key = 0;
    bool isRepeat = false;
    bool hasCtrl = false;
    bool hasShift = false;
};

class Window
{
public:

    explicit Window(const std::string& title);

    Window(const Window&) = delete;

    Window(Window&&) = delete;

    auto operator=(const Window&) -> Window& = delete;

    auto operator=(Window&&) -> Window& = delete;

    ~Window();

    auto beginFrame() -> void;

    auto endFrame() -> void;

    auto stayAwake() -> void;

    // * can be called from any thread.
    static auto wake() -> void;

    auto setTitle(const std::string& title) -> void;

    auto close() -> void;

    auto hide() -> void;

    [[nodiscard]] auto isOpen() const -> bool;

    [[nodiscard]] auto keyPresses() const -> const std::vector<KeyPress>&;

    [[nodiscard]] auto isDown(int key) const -> bool;

    auto release(int key) -> void;

    [[nodiscard]] auto takeDroppedFile() -> std::optional<std::filesystem::path>;

private:

    GLFWwindow* handle_ = nullptr;
    std::string title_;
    std::optional<std::filesystem::path> dropped_;
    std::vector<KeyPress> presses_;
    std::set<int> heldKeys_;
    int awakeFrames_ = 3;
};

class Texture2D
{
public:

    Texture2D() = default;

    Texture2D(const Texture2D&) = delete;

    Texture2D(Texture2D&& other) noexcept;

    auto operator=(const Texture2D&) -> Texture2D& = delete;

    auto operator=(Texture2D&& other) noexcept -> Texture2D&;

    ~Texture2D();

    auto update(const Image<Rgba8>& image) -> void;

    [[nodiscard]] auto id() const -> unsigned;

    [[nodiscard]] auto size() const -> Extent;

private:

    unsigned id_ = 0;
    Extent size_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_WINDOW_HPP
