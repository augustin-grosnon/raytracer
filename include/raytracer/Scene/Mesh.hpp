#ifndef RAYTRACER_SCENE_MESH_HPP
#define RAYTRACER_SCENE_MESH_HPP

#include "raytracer/Error.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Material.hpp"

#include <filesystem>
#include <vector>

namespace raytracer
{

// * a material that comes with the mesh.
struct MeshMaterial
{
    Material material;
    Vec3 color{1};
    std::filesystem::path image;
    std::filesystem::path normalMap;
};

struct Mesh
{
    std::vector<Facet> facets;

    // * the material is a place in `materials`, when the file has some.
    std::vector<FacetAttributes> attributes;
    std::vector<MeshMaterial> materials;
};

[[nodiscard]] auto loadMesh(const std::filesystem::path& path, bool isSmooth) -> Result<Mesh>;

} // namespace raytracer

#endif // RAYTRACER_SCENE_MESH_HPP
