#ifndef RAYTRACER_SCENE_SCENE_HPP
#define RAYTRACER_SCENE_SCENE_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Environment.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Medium.hpp"
#include "raytracer/Scene/RenderSettings.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/Texture.hpp"

#include <cstdint>
#include <vector>

namespace raytracer
{

struct Scene
{
    static constexpr std::uint32_t mostMedia = 32;

    RenderSettings settings;
    Camera camera;
    Environment environment;
    std::vector<Image<Rgba8>> images;
    std::vector<Texture> textures;
    std::vector<Material> materials;
    std::vector<Medium> media;
    std::vector<Facet> facets;
    std::vector<FacetAttributes> facetAttributes;
    std::vector<Shape> shapes;
    std::vector<SceneObject> objects;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_SCENE_HPP
