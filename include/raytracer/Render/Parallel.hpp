#ifndef RAYTRACER_RENDER_PARALLEL_HPP
#define RAYTRACER_RENDER_PARALLEL_HPP

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace raytracer
{

[[nodiscard]] inline auto hardwareThreads() -> int
{
    return std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
}

template <typename Task>
auto parallelFor(
    std::size_t count, int threads, const Task& task
) -> void
{
    std::atomic<std::size_t> next = 0;

    const auto work = [&] -> void {
        for (auto index = next++; index < count; index = next++)
        {
            task(index);
        }
    };

    std::vector<std::jthread> helpers;
    const auto useful = std::min(static_cast<std::size_t>(threads), count);

    for (auto helper = std::size_t{1}; helper < useful; ++helper)
    {
        helpers.emplace_back(work);
    }

    work();
}

} // namespace raytracer

#endif // RAYTRACER_RENDER_PARALLEL_HPP
