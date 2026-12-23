#ifndef RAYTRACER_GPU_GPUSCENE_HPP
#define RAYTRACER_GPU_GPUSCENE_HPP

#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace raytracer
{

inline constexpr auto nodeWidth = std::size_t{4};

struct GpuNode : WideNode<nodeWidth>
{
    std::array<std::uint32_t, nodeWidth> padding{};
};

struct GpuFacet
{
    Vec4 origin;
    Vec4 edge1;
    Vec4 edge2;

    [[nodiscard]] static auto from(const Facet& facet) -> GpuFacet;
};

struct GpuSurroundings
{
    Vec3 color;
    float rotation = 0;
    Vec3 sunDirection;
    float sunReach = 0;
    Vec3 sunRadiance;
    float sunShare = 0;

    [[nodiscard]] static auto from(const PreparedScene& prepared) -> GpuSurroundings;
};

struct GpuImage
{
    std::uint32_t offset = 0;
    Extent size;
};

struct GpuScene
{
    static constexpr auto itemsPerGroup = std::size_t{64};

    std::vector<GpuNode> nodes;
    std::vector<GpuFacet> facets;
    std::vector<std::uint32_t> order;
    std::vector<GpuImage> images;
    std::vector<Rgba8> texels;
    std::size_t firstEndless = 0;

    [[nodiscard]] static auto from(const Scene& scene) -> GpuScene;

    [[nodiscard]] auto buildOptions(const PreparedScene& prepared) const -> std::string;

private:

    auto addFacetsOf(const Scene& scene) -> void;
};

} // namespace raytracer

#endif // RAYTRACER_GPU_GPUSCENE_HPP
