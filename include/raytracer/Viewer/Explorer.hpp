#ifndef RAYTRACER_VIEWER_EXPLORER_HPP
#define RAYTRACER_VIEWER_EXPLORER_HPP

#include "raytracer/Cpu/PathTracer.hpp"
#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Viewer/PathStory.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace raytracer
{

class Explorer
{
public:

    struct Sight
    {
        Surface surface;
        std::optional<std::uint32_t> object;
    };

    struct Map
    {
        Image<std::int32_t> materials;
        Image<std::int32_t> objects;
    };

    explicit Explorer(
        std::shared_ptr<const PreparedScene> scene, std::span<const SceneObject> objects = {}
    );

    [[nodiscard]] auto scene() const -> const PreparedScene&;

    [[nodiscard]] auto look(const Camera& camera, Extent size, const Vec2& pixel) const
        -> std::optional<Sight>;

    // * the material and the object of each pixel, or none.
    [[nodiscard]] auto map(const Camera& camera, Extent size) const -> Map;

    [[nodiscard]] auto isHidden(const Vec3& point, const Vec3& from) const -> bool;

    // * the film stands in front of the eye, at a share of the focus distance.
    [[nodiscard]] auto cameraPath(
        const Camera& camera, Extent size, const Vec2& pixel, float filmShare, std::uint32_t sample
    ) const -> PathStory;

    [[nodiscard]] auto
    lampPaths(const Camera& camera, Extent size, std::uint32_t first, std::size_t count) const
        -> std::vector<PathStory>;

private:

    [[nodiscard]] auto objectOf(const Hit& hit) const -> std::int32_t;

    std::shared_ptr<const PreparedScene> scene_;
    PathTracer tracer_;
    std::vector<std::int32_t> facetObjects_;
    std::vector<std::int32_t> shapeObjects_;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_EXPLORER_HPP
