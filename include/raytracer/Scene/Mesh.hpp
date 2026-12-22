#ifndef RAYTRACER_SCENE_MESH_HPP
#define RAYTRACER_SCENE_MESH_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Scene/Facet.hpp"

#include <filesystem>
#include <vector>

namespace raytracer
{

struct Mesh
{
    std::vector<Facet> facets;
    std::vector<FacetAttributes> attributes;
};

[[nodiscard]] auto loadMesh(const std::filesystem::path& path, bool isSmooth) -> Result<Mesh>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_MESH_HPP
