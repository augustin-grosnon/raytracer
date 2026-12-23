#ifndef RAYTRACER_VIEWER_THUMBNAILS_HPP
#define RAYTRACER_VIEWER_THUMBNAILS_HPP

#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Viewer/Window.hpp"

#include <condition_variable>
#include <filesystem>
#include <map>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

namespace raytracer
{

// * small renders of the scenes, made one at a time while the main image leaves some time.
class Thumbnails
{
public:

    static constexpr Extent size{.width = 256, .height = 144};

    Thumbnails();

    // * the picture of a scene. Nothing at first, asking for it puts it in the queue.
    [[nodiscard]] auto find(const std::filesystem::path& scene) -> const Texture2D*;

    auto forget(const std::filesystem::path& scene) -> void;

    auto setPaused(bool isPaused) -> void;

private:

    auto work(const std::stop_token& stop) -> void;

    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::vector<std::filesystem::path> queue_;
    std::map<std::filesystem::path, Image<Rgba8>> finished_;
    bool isPaused_ = false;

    std::map<std::filesystem::path, Texture2D> textures_;
    std::jthread worker_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_THUMBNAILS_HPP
