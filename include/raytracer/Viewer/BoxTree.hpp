#ifndef RAYTRACER_VIEWER_BOXTREE_HPP
#define RAYTRACER_VIEWER_BOXTREE_HPP

#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Ray.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace raytracer
{

// * what happens when a ray opens the boxes it entered one level above.
struct BoxLevel
{
    std::vector<Bounds> crossed;
    std::vector<Bounds> skipped;
    std::size_t tested = 0;
    std::size_t entered = 0;

    // * triangles and shapes in the boxes that the ray crossed so far.
    std::size_t left = 0;
};

// * the same boxes as the CPU renderer, kept in a form that can be shown.
class BoxTree
{
public:

    explicit BoxTree(const Scene& scene);

    [[nodiscard]] auto total() const -> std::size_t;

    [[nodiscard]] auto levelsAlong(const Ray& ray, float farthest) const -> std::vector<BoxLevel>;

private:

    [[nodiscard]] auto boundsOf(std::size_t node, std::size_t slot) const -> Bounds;

    auto countBelow(std::size_t node) -> std::size_t;

    WideBvh<laneCount> tree_;
    std::vector<std::size_t> counts_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_BOXTREE_HPP
