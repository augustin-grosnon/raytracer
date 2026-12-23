#include "raytracer/Scene/Gltf.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/Mesh.hpp"

#include <array>
#include <cgltf.h>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace raytracer
{

namespace
{

using Data = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;

// * an image inside of the file has no path and is left out.
auto pathOf(
    const cgltf_texture_view& view, const std::filesystem::path& folder
) -> std::filesystem::path
{
    if (view.texture == nullptr || view.texture->image == nullptr ||
        view.texture->image->uri == nullptr)
    {
        return {};
    }

    std::string uri = view.texture->image->uri;

    if (uri.starts_with("data:"))
    {
        return {};
    }

    uri.resize(cgltf_decode_uri(uri.data()));
    return folder / uri;
}

auto materialFrom(
    const cgltf_material& source, const std::filesystem::path& folder
) -> MeshMaterial
{
    const auto& surface = source.pbr_metallic_roughness;
    const auto toColor = [](std::span<const float> values) -> Vec3 {
        return {values[0], values[1], values[2]};
    };
    const auto emitted = toColor(source.emissive_factor);

    MeshMaterial result{
        .material =
            {.kind = MaterialKind::Plastic,
             .roughness = surface.roughness_factor,
             .refractiveIndex = source.has_ior != 0 ? source.ior.ior : 1.5F},
        .color = toColor(surface.base_color_factor),
        .image = pathOf(surface.base_color_texture, folder),
        .normalMap = pathOf(source.normal_texture, folder),
    };

    if (largest(emitted) > 0)
    {
        const auto strength =
            source.has_emissive_strength != 0 ? source.emissive_strength.emissive_strength : 1.0F;
        result.material.kind = MaterialKind::Light;
        result.material.intensity = largest(emitted) * strength;
        result.color = emitted / largest(emitted);
        result.image = pathOf(source.emissive_texture, folder);
    }
    else if (source.has_transmission != 0 && source.transmission.transmission_factor > 0.5F)
    {
        result.material.kind = MaterialKind::Glass;
    }
    // ! the factor stays at 1 when a texture tells which parts are metal, and it is not read.
    else if (
        surface.metallic_roughness_texture.texture == nullptr && surface.metallic_factor > 0.5F)
    {
        result.material.kind = MaterialKind::Metal;
    }

    return result;
}

auto transformOf(
    const cgltf_node& node
) -> Transform
{
    std::array<float, 16> matrix{};
    cgltf_node_transform_world(&node, matrix.data());
    return {
        .x = {matrix[0], matrix[1], matrix[2]},
        .y = {matrix[4], matrix[5], matrix[6]},
        .z = {matrix[8], matrix[9], matrix[10]},
        .translation = {matrix[12], matrix[13], matrix[14]},
    };
}

class GltfReader
{
public:

    GltfReader(
        const cgltf_data& data, const std::filesystem::path& folder
    )
        : data_(data)
    {
        for (const auto& material : std::span(data.materials, data.materials_count))
        {
            mesh_.materials.push_back(materialFrom(material, folder));
        }
    }

    [[nodiscard]] auto read() -> Mesh
    {
        const auto* const scene = data_.scene != nullptr ? data_.scene : data_.scenes;

        if (scene != nullptr)
        {
            for (const auto* const node : std::span(scene->nodes, scene->nodes_count))
            {
                addNode(*node);
            }
        }

        return std::move(mesh_);
    }

private:

    auto addNode(
        const cgltf_node& node
    ) -> void
    {
        if (node.mesh != nullptr)
        {
            const auto transform = transformOf(node);

            for (const auto& primitive :
                 std::span(node.mesh->primitives, node.mesh->primitives_count))
            {
                addPrimitive(primitive, transform);
            }
        }

        for (const auto* const child : std::span(node.children, node.children_count))
        {
            addNode(*child);
        }
    }

    auto addPrimitive(
        const cgltf_primitive& primitive, const Transform& transform
    ) -> void
    {
        const auto* const positions =
            cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);

        if (primitive.type != cgltf_primitive_type_triangles || positions == nullptr)
        {
            return;
        }

        const auto* const normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);
        const auto* const uvs = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0);
        const auto toObject = transform.inverse();
        const auto isMirrored = transform.determinant() < 0;
        const auto material = materialOf(primitive);
        const auto count =
            primitive.indices != nullptr ? primitive.indices->count : positions->count;

        for (auto first = std::size_t{0}; first + 3 <= count; first += 3)
        {
            std::array corners{first, first + 1, first + 2};

            if (isMirrored)
            {
                std::swap(corners[1], corners[2]);
            }

            std::array<Vec3, 3> points;
            FacetAttributes attributes;
            attributes.material = material;

            for (auto corner = std::size_t{0}; corner < corners.size(); ++corner)
            {
                const auto index =
                    primitive.indices != nullptr
                        ? cgltf_accessor_read_index(primitive.indices, corners[corner])
                        : corners[corner];
                points[corner] = transform.point(vectorAt(*positions, index));

                if (normals != nullptr)
                {
                    const auto normal = toObject.transposedVector(vectorAt(*normals, index));
                    attributes.normals[corner] =
                        dot(normal, normal) > 0 ? normalize(normal) : Vec3{};
                }

                if (uvs != nullptr)
                {
                    std::array<float, 2> uv{};
                    cgltf_accessor_read_float(uvs, index, uv.data(), uv.size());
                    attributes.uvs[corner] = {.x = uv[0], .y = 1 - uv[1]};
                }
            }

            mesh_.facets.push_back({
                .origin = points[0],
                .edge1 = points[1] - points[0],
                .edge2 = points[2] - points[0],
            });
            mesh_.attributes.push_back(attributes);
        }
    }

    [[nodiscard]] static auto vectorAt(
        const cgltf_accessor& accessor, std::size_t index
    ) -> Vec3
    {
        std::array<float, 3> values{};
        cgltf_accessor_read_float(&accessor, index, values.data(), values.size());
        return {values[0], values[1], values[2]};
    }

    [[nodiscard]] auto materialOf(
        const cgltf_primitive& primitive
    ) -> std::uint32_t
    {
        if (primitive.material != nullptr)
        {
            return static_cast<std::uint32_t>(cgltf_material_index(&data_, primitive.material));
        }

        if (!plain_)
        {
            plain_ = static_cast<std::uint32_t>(mesh_.materials.size());
            mesh_.materials.push_back({.color = Vec3{0.8F}});
        }

        return *plain_;
    }

    const cgltf_data& data_;
    Mesh mesh_;
    std::optional<std::uint32_t> plain_;
};

} // namespace

auto isGltf(
    const std::filesystem::path& path
) -> bool
{
    return path.extension() == ".gltf" || path.extension() == ".glb";
}

auto loadGltf(
    const std::filesystem::path& path
) -> Result<Mesh>
{
    const auto fail = [&](std::string_view reason) -> std::unexpected<Error> {
        return std::unexpected(Error{std::format("{}: {}", path.string(), reason)});
    };
    const cgltf_options options{};
    cgltf_data* parsed = nullptr;

    if (cgltf_parse_file(&options, path.c_str(), &parsed) != cgltf_result_success)
    {
        return fail("cannot read this glTF file");
    }

    const Data data(parsed, cgltf_free);

    if (cgltf_load_buffers(&options, data.get(), path.c_str()) != cgltf_result_success)
    {
        return fail("cannot read the buffers of this glTF file");
    }

    // ! the readers of accessors trust the sizes in the file.
    if (cgltf_validate(data.get()) != cgltf_result_success)
    {
        return fail("this glTF file is damaged");
    }

    for (const auto& name : std::span(data->extensions_required, data->extensions_required_count))
    {
        if (std::string_view(name) == "KHR_draco_mesh_compression" ||
            std::string_view(name) == "EXT_meshopt_compression")
        {
            return fail("compressed glTF meshes are not supported");
        }
    }

    auto mesh = GltfReader(*data, path.parent_path()).read();

    if (mesh.facets.empty())
    {
        return fail("this glTF file has no triangles");
    }

    return mesh;
}

} // namespace raytracer
