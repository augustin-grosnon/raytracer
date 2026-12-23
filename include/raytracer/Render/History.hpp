#ifndef RAYTRACER_RENDER_HISTORY_HPP
#define RAYTRACER_RENDER_HISTORY_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Film.hpp"

#include <cstddef>
#include <vector>

namespace raytracer
{

// * the reuse comes from Schied et al., Spatiotemporal Variance-Guided Filtering, 2017.
class History
{
public:

    [[nodiscard]] auto blend(const Film& frame, const CameraRays& camera) -> const Film&;

    [[nodiscard]] auto add(const Film& frame, const CameraRays& camera) -> const Film&;

    // * lets new frames replace the old ones faster, after a change of the scene.
    auto fade() -> void;

    auto forget() -> void;

    struct Sight
    {
        Vec3 point;
        float distance = 0;
        Vec3 normal;
        bool isEnvironment = false;
        bool isKnown = false;

        bool isMixed = false;
    };

private:

    auto reuse(int x, int y) -> void;

    Film film_;
    Film next_;
    std::vector<Sight> sights_;
    std::vector<Sight> nextSights_;
    CameraRays camera_;
};

} // namespace raytracer

#endif // RAYTRACER_RENDER_HISTORY_HPP
