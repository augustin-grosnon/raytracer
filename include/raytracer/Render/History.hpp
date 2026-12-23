#ifndef RAYTRACER_RENDER_HISTORY_HPP
#define RAYTRACER_RENDER_HISTORY_HPP

#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Render/Film.hpp"

#include <cstddef>
#include <vector>

namespace raytracer
{

// * reuses the light of the previous frames while the camera moves, like the first step of
// * Schied et al., Spatiotemporal Variance-Guided Filtering, 2017.
class History
{
public:

    // * a frame with what the history knows of it. The frames can have different sizes.
    [[nodiscard]] auto blend(const Film& frame, const CameraRays& camera) -> const Film&;

    [[nodiscard]] auto add(const Film& frame, const CameraRays& camera) -> const Film&;

    auto forget() -> void;

    struct Sight
    {
        Vec3 point;
        float distance = 0;
        Vec3 normal;
        bool isEnvironment = false;
        bool isKnown = false;

        // * on the outline of an object, where the light of several surfaces mixes.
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
