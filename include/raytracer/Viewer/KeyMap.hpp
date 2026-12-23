#ifndef RAYTRACER_VIEWER_KEYMAP_HPP
#define RAYTRACER_VIEWER_KEYMAP_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace raytracer
{

enum class Action : std::uint8_t
{
    Forward,
    Backward,
    Left,
    Right,
    Up,
    Down,
    Faster,
    ResetCamera,
    Previous,
    Next,
    HidePanel,
    SaveImage,
    Undo,
    Duplicate,
    Delete
};

inline constexpr auto actionCount = std::size_t{15};

[[nodiscard]] constexpr auto needsCtrl(
    Action action
) -> bool
{
    return action == Action::Undo || action == Action::Duplicate;
}

class KeyMap
{
public:

    // ! keys are the scancodes of GLFW, which do not depend on the layout.
    using Keys = std::array<int, actionCount>;

    explicit KeyMap(const Keys& keys);

    [[nodiscard]] auto keyOf(Action action) const -> int;

    // * an action that already has this key takes the old one.
    auto bind(Action action, int key) -> void;

    // * without the unchanged keys, which can follow the layout.
    [[nodiscard]] auto changesFrom(const KeyMap& usual) const -> std::string;

    auto read(std::string_view text) -> void;

    friend auto operator==(const KeyMap&, const KeyMap&) -> bool = default;

private:

    Keys keys_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_KEYMAP_HPP
