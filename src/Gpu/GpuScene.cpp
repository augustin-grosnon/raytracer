#include "raytracer/Gpu/GpuScene.hpp"

#include "raytracer/Accel/BinaryBvh.hpp"
#include "raytracer/Accel/WideBvh.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/AliasTable.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/CausticTarget.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Index.hpp"
#include "raytracer/Scene/Light.hpp"
#include "raytracer/Scene/LightTree.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"
#include "raytracer/Scene/Noise.hpp"
#include "raytracer/Scene/PreparedScene.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

auto stackSize(
    const std::vector<GpuNode>& nodes
) -> std::uint32_t
{
    auto deepest = 0U;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pending{{0, 1}};

    while (!pending.empty())
    {
        const auto [index, depth] = pending.back();
        pending.pop_back();
        deepest = std::max(deepest, depth);

        for (const auto child : nodes[index].children)
        {
            if (child != 0 && !ChildReference::isLeaf(child))
            {
                pending.emplace_back(child, depth + 1);
            }
        }
    }

    return (deepest * (static_cast<std::uint32_t>(nodeWidth) - 1)) + 1;
}

} // namespace

auto GpuFacet::from(
    const Facet& facet
) -> GpuFacet
{
    const auto widen = [](const Vec3& value, float w = 0) -> Vec4 {
        return {.x = value.x, .y = value.y, .z = value.z, .w = w};
    };

    return {
        .origin = widen(facet.origin, std::bit_cast<float>(facet.kind)),
        .edge1 = widen(facet.edge1),
        .edge2 = widen(facet.edge2),
    };
}

auto GpuSurroundings::from(
    const PreparedScene& prepared
) -> GpuSurroundings
{
    const auto& environment = prepared.scene.environment;
    const auto& sun = environment.sun;

    return {
        .color = environment.color,
        .rotation = environment.rotation,
        .sunDirection = sun.direction,
        .sunReach = sun.reach,
        .sunRadiance = sun.radiance,
        .sunShare = prepared.sunShare,
    };
}

auto GpuScene::from(
    const Scene& scene
) -> GpuScene
{
    GpuScene result;
    auto wide = WideBvh<nodeWidth>::from(BinaryBvh::build(scene, nodeWidth));
    result.nodes.reserve(wide.nodes.size());
    std::ranges::transform(
        wide.nodes,
        std::back_inserter(result.nodes),
        [](const WideNode<nodeWidth>& node) -> GpuNode { return {node}; }
    );
    result.order = std::move(wide.primitives);
    result.facets.resize(scene.facets.size());
    result.addFacetsOf(scene);
    std::ranges::transform(scene.facets, std::back_inserter(result.facets), GpuFacet::from);

    result.firstEndless = result.order.size();

    for (auto index = std::uint32_t{0}; index < scene.shapes.size(); ++index)
    {
        if (!scene.shapes[index].isBounded())
        {
            result.order.push_back(index);
        }
    }

    for (const auto& image : scene.images)
    {
        result.images.push_back(
            {.offset = static_cast<std::uint32_t>(result.texels.size()), .size = image.size}
        );
        result.texels.append_range(image.pixels);
    }

    return result;
}

auto GpuScene::addFacetsOf(
    const Scene& scene
) -> void
{
    std::vector<std::uint32_t> facetOrder;

    for (auto& node : nodes)
    {
        for (auto& child : node.children)
        {
            if (!ChildReference::isLeaf(child) || ChildReference::isShape(child))
            {
                continue;
            }

            const auto first = facetOrder.size();
            const auto count = ChildReference::count(child);
            facetOrder.append_range(std::span(order).subspan(ChildReference::index(child), count));
            child = ChildReference::leaf(static_cast<std::uint32_t>(first), count, false);
        }
    }

    for (auto index = std::size_t{0}; index < facetOrder.size(); ++index)
    {
        facets[index] = GpuFacet::from(scene.facets[facetOrder[index]]);
    }

    const auto shift = static_cast<std::uint32_t>(facetOrder.size());

    for (auto& node : nodes)
    {
        for (auto& child : node.children)
        {
            if (ChildReference::isLeaf(child) && ChildReference::isShape(child))
            {
                child += shift;
            }
        }
    }

    order.insert_range(order.begin(), facetOrder);
}

auto GpuScene::buildOptions(
    const PreparedScene& prepared
) const -> std::string
{
    const auto& scene = prepared.scene;
    const auto& environment = scene.environment;
    auto options = std::string("-cl-std=CL1.2 -cl-mad-enable -cl-no-signed-zeros");

    const auto define = [&](std::string_view name, const auto& value) -> void {
        options += std::format(" -D{}={}", name, value);
    };
    const auto defineIf = [&](std::string_view name, bool isNeeded) -> void {
        if (isNeeded)
        {
            define(name, 1);
        }
    };
    const auto hasShape = [&](ShapeKind kind) -> bool {
        return std::ranges::contains(scene.shapes, kind, &Shape::kind);
    };
    const auto hasTexture = [&](auto... kinds) -> bool {
        return std::ranges::any_of(scene.textures, [&](const Texture& texture) -> bool {
            return ((texture.kind == kinds) || ...);
        });
    };
    const auto hasNormalMaps =
        std::ranges::any_of(scene.materials, [](const Material& material) -> bool {
            return material.normalMap != none;
        });

    define("SIZE_Camera", sizeof(CameraRays));
    define("SIZE_Texture", sizeof(Texture));
    define("SIZE_Material", sizeof(Material));
    define("SIZE_Medium", sizeof(Medium));
    define("SIZE_Facet", sizeof(GpuFacet));
    define("SIZE_Attributes", sizeof(FacetAttributes));
    define("SIZE_Shape", sizeof(Shape));
    define("SIZE_Light", sizeof(Light));
    define("SIZE_LightNode", sizeof(LightNode));
    define("SIZE_CausticTarget", sizeof(CausticTarget));
    define("SIZE_AliasEntry", sizeof(AliasTable::Entry));
    define("SIZE_ImageInfo", sizeof(GpuImage));
    define("SIZE_NoiseTable", sizeof(NoiseTable));
    define("SIZE_Node", sizeof(GpuNode));

    define("GROUP_SIZE", itemsPerGroup);
    define("DEPTH", scene.settings.depth);
    define("FACET_COUNT", scene.facets.size());
    define("LIGHT_COUNT", prepared.lights.size());
    defineIf(
        "WEIGHS_LIGHTS", prepared.lights.size() > 1 && prepared.lights.size() <= mostWeighedLights
    );
    defineIf("HAS_LIGHT_TREE", !prepared.lightTree.nodes.empty());

    if (!prepared.causticTargets.empty())
    {
        define("TARGET_COUNT", prepared.causticTargets.size());
        options += std::format(" -DSCENE_REACH={:.9e}f", prepared.reach);
    }

    if (!nodes.empty())
    {
        define("STACK_SIZE", stackSize(nodes));
    }

    if (order.size() > firstEndless)
    {
        define("ENDLESS_FIRST", firstEndless);
        define("ENDLESS_COUNT", order.size() - firstEndless);
    }

    if (environment.image)
    {
        define("HAS_ENVIRONMENT_IMAGE", 1);
        define("ENVIRONMENT_WIDTH", environment.image->size.width);
        define("ENVIRONMENT_HEIGHT", environment.image->size.height);
    }

    defineIf("HAS_SHAPES", !scene.shapes.empty());
    defineIf("HAS_MENGER", hasShape(ShapeKind::Menger));
    defineIf("HAS_SIERPINSKI", hasShape(ShapeKind::Sierpinski));
    defineIf("HAS_TANGLECUBE", hasShape(ShapeKind::Tanglecube));
    defineIf("HAS_MOEBIUS", hasShape(ShapeKind::Moebius));
    defineIf("HAS_MEDIA", !scene.media.empty());
    defineIf("HAS_CHECKER", hasTexture(TextureKind::Checker));
    defineIf(
        "HAS_NOISE", hasTexture(TextureKind::Noise, TextureKind::Turbulence, TextureKind::Marble)
    );
    defineIf("HAS_IMAGES", !scene.images.empty());
    defineIf("HAS_NORMAL_MAPS", hasNormalMaps);
    defineIf(
        "HAS_GLOSS", std::ranges::any_of(scene.materials, [](const Material& material) -> bool {
            return material.kind == MaterialKind::Plastic ||
                   (material.kind == MaterialKind::Metal && material.roughness > 0);
        })
    );

    const auto hasMaterial = [&](const auto& matches) -> bool {
        return std::ranges::any_of(scene.materials, matches);
    };
    defineIf("HAS_ABSORPTION", prepared.absorbs);
    defineIf("HAS_FILM", hasMaterial([](const Material& material) -> bool {
                 return material.filmThickness > 0;
             }));
    defineIf("HAS_DISPERSION", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Glass && material.dispersion > 0;
             }));
    defineIf("HAS_ROUGH_GLASS", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Glass && !isSmooth(material);
             }));
    defineIf("HAS_ROUGH_DIFFUSE", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Diffuse && material.roughness > 0;
             }));

    defineIf("HAS_BRUSHED", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Metal && material.brushed > 0;
             }));
    defineIf("HAS_VELVET", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Velvet;
             }));
    defineIf("HAS_PAPER", hasMaterial([](const Material& material) -> bool {
                 return material.kind == MaterialKind::Paper;
             }));

    return options;
}

} // namespace raytracer
