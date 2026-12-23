#include "raytracer/Viewer/Keyboard.hpp"

#include "raytracer/Viewer/KeyMap.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

namespace raytracer
{

namespace
{

constexpr std::array namedKeys{
    std::pair{GLFW_KEY_SPACE, "Space"},
    std::pair{GLFW_KEY_TAB, "Tab"},
    std::pair{GLFW_KEY_ENTER, "Enter"},
    std::pair{GLFW_KEY_BACKSPACE, "Backspace"},
    std::pair{GLFW_KEY_INSERT, "Insert"},
    std::pair{GLFW_KEY_DELETE, "Delete"},
    std::pair{GLFW_KEY_HOME, "Home"},
    std::pair{GLFW_KEY_END, "End"},
    std::pair{GLFW_KEY_PAGE_UP, "Page up"},
    std::pair{GLFW_KEY_PAGE_DOWN, "Page down"},
    std::pair{GLFW_KEY_LEFT, "Left"},
    std::pair{GLFW_KEY_RIGHT, "Right"},
    std::pair{GLFW_KEY_UP, "Up"},
    std::pair{GLFW_KEY_DOWN, "Down"},
    std::pair{GLFW_KEY_LEFT_SHIFT, "Shift"},
    std::pair{GLFW_KEY_RIGHT_SHIFT, "Right shift"},
    std::pair{GLFW_KEY_LEFT_ALT, "Alt"},
    std::pair{GLFW_KEY_RIGHT_ALT, "Right alt"},
    std::pair{GLFW_KEY_CAPS_LOCK, "Caps lock"},
};

auto keyThatTypes(
    std::string_view letter
) -> int
{
    for (auto key = GLFW_KEY_APOSTROPHE; key <= GLFW_KEY_WORLD_2; ++key)
    {
        const auto scancode = glfwGetKeyScancode(key);
        const auto* const name = scancode > 0 ? glfwGetKeyName(key, scancode) : nullptr;

        if (name != nullptr && letter == name)
        {
            return scancode;
        }
    }

    return glfwGetKeyScancode(std::toupper(static_cast<unsigned char>(letter.front())));
}

auto fileOfKeys() -> std::filesystem::path
{
    // NOLINTBEGIN(concurrency-mt-unsafe)
    if (const auto* const folder = std::getenv("XDG_CONFIG_HOME");
        folder != nullptr && *folder != '\0')
    {
        return std::filesystem::path(folder) / "raytracer" / "keys";
    }

    const auto* const home = std::getenv("HOME");
    // NOLINTEND(concurrency-mt-unsafe)
    return std::filesystem::path(home != nullptr ? home : ".") / ".config" / "raytracer" / "keys";
}

} // namespace

auto usualKeys() -> KeyMap
{
    KeyMap::Keys keys{};
    const auto set = [&](Action action, int key) -> void {
        keys.at(static_cast<std::size_t>(action)) = key;
    };
    const auto place = [&](Action action, int key) -> void {
        set(action, glfwGetKeyScancode(key));
    };

    place(Action::Forward, GLFW_KEY_W);
    place(Action::Backward, GLFW_KEY_S);
    place(Action::Left, GLFW_KEY_A);
    place(Action::Right, GLFW_KEY_D);
    place(Action::Up, GLFW_KEY_SPACE);
    place(Action::Down, GLFW_KEY_C);
    place(Action::Faster, GLFW_KEY_LEFT_SHIFT);
    place(Action::Previous, GLFW_KEY_LEFT);
    place(Action::Next, GLFW_KEY_RIGHT);
    place(Action::HidePanel, GLFW_KEY_TAB);
    place(Action::Delete, GLFW_KEY_DELETE);
    set(Action::Undo, keyThatTypes("z"));
    set(Action::Duplicate, keyThatTypes("d"));

    for (const auto& [action, letter, position] :
         {std::tuple{Action::ResetCamera, "r", GLFW_KEY_R},
          std::tuple{Action::SaveImage, "p", GLFW_KEY_P}})
    {
        const auto key = keyThatTypes(letter);
        set(action, std::ranges::contains(keys, key) ? glfwGetKeyScancode(position) : key);
    }

    return KeyMap(keys);
}

auto savedKeys() -> KeyMap
{
    auto keys = usualKeys();

    if (std::ifstream file(fileOfKeys()); file)
    {
        keys.read(std::string{std::istreambuf_iterator(file), {}});
    }

    return keys;
}

auto saveKeys(
    const KeyMap& keys
) -> bool
{
    const auto file = fileOfKeys();
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream output(file, std::ios::trunc);
    output << keys.changesFrom(usualKeys());
    return static_cast<bool>(output.flush());
}

auto keyName(
    int key
) -> std::string
{
    for (const auto& [known, name] : namedKeys)
    {
        if (glfwGetKeyScancode(known) == key)
        {
            return name;
        }
    }

    for (auto number = 0; number < 12; ++number)
    {
        if (glfwGetKeyScancode(GLFW_KEY_F1 + number) == key)
        {
            return std::format("F{}", number + 1);
        }
    }

    const auto* const typed = glfwGetKeyName(GLFW_KEY_UNKNOWN, key);

    if (typed == nullptr || *typed == '\0')
    {
        return std::format("Key {}", key);
    }

    std::string name = typed;
    std::ranges::transform(name, name.begin(), [](unsigned char letter) -> char {
        return static_cast<char>(letter < 128 ? std::toupper(letter) : letter);
    });
    return name;
}

auto keysOf(
    const KeyMap& keys, Action action
) -> std::string
{
    return (needsCtrl(action) ? "Ctrl " : "") + keyName(keys.keyOf(action));
}

} // namespace raytracer
