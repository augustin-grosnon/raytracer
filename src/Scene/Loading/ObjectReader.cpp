#include "raytracer/Scene/Loading/ObjectReader.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Transform.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Fractal.hpp"
#include "raytracer/Scene/Loading/FileResolver.hpp"
#include "raytracer/Scene/Loading/MaterialReader.hpp"
#include "raytracer/Scene/Loading/SettingReader.hpp"
#include "raytracer/Scene/Mesh.hpp"
#include "raytracer/Scene/Scene.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Scene/Shape.hpp"
#include "raytracer/Scene/Waves.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

auto readTransforms(
    const Setting& object, const Vec3& center
) -> Transform
{
    Transform result;
    auto pivot = center;
    readOptional(object, "pivot", pivot, toVector);

    if (!object.exists("transforms"))
    {
        return result;
    }

    expectList(object["transforms"]);

    for (const auto& step : object["transforms"])
    {
        const auto applyAroundPivot = [&](const Transform& transform) -> void {
            result =
                Transform::translate(pivot) * transform * Transform::translate(-pivot) * result;
        };

        if (step.exists("translate"))
        {
            expectKeys(step, {"translate"});
            const auto offset = toVector(step["translate"]);
            result = Transform::translate(offset) * result;

            if (!object.exists("pivot"))
            {
                pivot += offset;
            }
        }
        else if (step.exists("scale"))
        {
            expectKeys(step, {"scale"});
            const auto& scale = step["scale"];
            const auto factors = scale.isNumber() ? Vec3{toFloat(scale)} : toVector(scale);

            if (factors.x * factors.y * factors.z == 0)
            {
                throw SceneError(scale, "a scale cannot be 0");
            }

            applyAroundPivot(Transform::scale(factors));
        }
        else if (step.exists("rotate"))
        {
            expectKeys(step, {"rotate", "axis"});
            applyAroundPivot(
                Transform::rotate(toAxis(required(step, "axis")), toFloat(step["rotate"]))
            );
        }
        else if (step.exists("shear"))
        {
            expectKeys(step, {"shear", "axis"});
            const auto axis = toAxis(required(step, "axis"));
            const auto shift = toVector(step["shear"]);
            const auto slide = shift - (axis * dot(axis, shift));
            applyAroundPivot({
                .x = Vec3{1, 0, 0} + (slide * axis.x),
                .y = Vec3{0, 1, 0} + (slide * axis.y),
                .z = Vec3{0, 0, 1} + (slide * axis.z),
            });
        }
        else
        {
            throw SceneError(step, "expected translate, scale, rotate or shear");
        }
    }

    return result;
}

auto readLevels(
    const Setting& object, int usual, int most
) -> float
{
    auto levels = usual;
    readOptional(object, "levels", levels, toCount);

    if (levels > most)
    {
        throw SceneError(object["levels"], std::format("expected at most {} levels", most));
    }

    return static_cast<float>(levels);
}

auto standingPyramid(
    float side
) -> Transform
{
    constexpr auto degrees = 54.7356103F;
    const auto scale = side / (2 * std::numbers::sqrt2_v<float>);
    return Transform::translate({0, scale * std::numbers::inv_sqrt3_v<float>, 0}) *
           Transform::rotate({-1, 0, 1}, degrees) * Transform::scale(Vec3{scale});
}

auto boxMesh(
    const Vec3& a, const Vec3& b
) -> Mesh
{
    const auto lower = minimum(a, b);
    const auto size = maximum(a, b) - lower;
    const Vec3 x{size.x, 0, 0};
    const Vec3 y{0, size.y, 0};
    const Vec3 z{0, 0, size.z};
    const auto quad = [](const Vec3& corner, const Vec3& u, const Vec3& v) -> Facet {
        return {.origin = corner, .edge1 = u, .edge2 = v, .kind = FacetKind::Quad};
    };

    return {
        .facets =
            {quad(lower + z, x, y),
             quad(lower + x + z, -z, y),
             quad(lower + x, -x, y),
             quad(lower, z, y),
             quad(lower + y + z, x, -z),
             quad(lower, x, z)},
        .attributes = std::vector<FacetAttributes>(6),
    };
}

} // namespace

ObjectReader::ObjectReader(
    Scene& scene, Geometry& geometry, const FileResolver& files, MaterialReader& materials
)
    : scene_(scene)
    , geometry_(geometry)
    , files_(files)
    , materials_(materials)
{
}

auto ObjectReader::read(
    const Setting& object
) -> void
{
    const auto& typeSetting = required(object, "type");
    const auto type = toText(typeSetting);
    name_ = std::format("{}-{}", type, scene_.objects.size() + 1);
    const auto vector = [&](const char* key) -> Vec3 { return toVector(required(object, key)); };
    const auto positive = [&](const char* key) -> float {
        return toPositive(required(object, key));
    };
    const auto expect = [&](std::initializer_list<std::string_view> own) -> void {
        std::vector<std::string_view> extra{own};
        extra.append_range(
            std::array<std::string_view, 5>{"type", "material", "medium", "transforms", "pivot"}
        );

        for (const auto& child : object)
        {
            if (!std::ranges::contains(extra, std::string_view(child.getName())))
            {
                throw SceneError(
                    child, std::format("unknown setting \"{}\" for a {}", child.getName(), type)
                );
            }
        }
    };

    if (type == "sphere")
    {
        expect({"center", "radius"});
        addShape(object, ShapeKind::Sphere, Transform::scale(Vec3{positive("radius")}));
    }
    else if (type == "cylinder" || type == "cone")
    {
        expect({"center", "radius", "height"});
        const auto radius = positive("radius");
        addShape(
            object,
            type == "cone" ? ShapeKind::Cone : ShapeKind::Cylinder,
            Transform::scale({radius, positive("height"), radius})
        );
    }
    else if (type == "torus")
    {
        expect({"center", "radius", "tubeRadius"});
        const auto radius = positive("radius");
        addShape(
            object,
            ShapeKind::Torus,
            Transform::scale(Vec3{radius}),
            positive("tubeRadius") / radius
        );
    }
    else if (type == "infiniteCylinder")
    {
        expect({"center", "radius"});
        addShape(object, ShapeKind::InfiniteCylinder, Transform::scale(Vec3{positive("radius")}));
    }
    else if (type == "infiniteCone")
    {
        expect({"center"});
        addShape(object, ShapeKind::InfiniteCone, {});
    }
    else if (type == "menger")
    {
        expect({"center", "size", "levels"});
        addShape(
            object,
            ShapeKind::Menger,
            Transform::scale(Vec3{positive("size") / 2}),
            readLevels(object, 4, MengerSponge::mostLevels)
        );
    }
    else if (type == "sierpinski")
    {
        expect({"center", "size", "levels"});
        addShape(
            object,
            ShapeKind::Sierpinski,
            standingPyramid(positive("size")),
            readLevels(object, 6, SierpinskiPyramid::mostLevels)
        );
    }
    else if (type == "tanglecube")
    {
        expect({"center", "size"});
        addShape(object, ShapeKind::Tanglecube, Transform::scale(Vec3{positive("size") / 2}));
    }
    else if (type == "moebius")
    {
        expect({"center", "radius", "width"});
        const auto radius = positive("radius");
        const auto& width = required(object, "width");
        const auto halfWidth = toPositive(width) / (2 * radius);

        if (halfWidth >= 1)
        {
            throw SceneError(width, "the width must be less than twice the radius");
        }

        addShape(object, ShapeKind::Moebius, Transform::scale(Vec3{radius}), halfWidth);
    }
    else if (type == "quad")
    {
        expect({"corner", "u", "v"});
        addFacets(
            object,
            {.facets = {{
                 .origin = vector("corner"),
                 .edge1 = vector("u"),
                 .edge2 = vector("v"),
                 .kind = FacetKind::Quad,
             }},
             .attributes = std::vector<FacetAttributes>(1)}
        );
    }
    else if (type == "triangle")
    {
        expect({"a", "b", "c"});
        const auto a = vector("a");
        addFacets(
            object,
            {.facets = {{.origin = a, .edge1 = vector("b") - a, .edge2 = vector("c") - a}},
             .attributes = std::vector<FacetAttributes>(1)}
        );
    }
    else if (type == "box")
    {
        expect({"from", "to"});
        addFacets(object, boxMesh(vector("from"), vector("to")));
    }
    else if (type == "waves")
    {
        expect({"from", "to", "height", "length", "seed"});
        Waves waves;
        readOptional(object, "height", waves.height, toPositive);
        readOptional(object, "length", waves.length, toPositive);
        readOptional(object, "seed", waves.seed, toCount);
        addFacets(object, wavesMesh(vector("from"), vector("to"), waves));
    }
    else if (type == "mesh")
    {
        expect({"path", "smooth"});
        const auto& path = required(object, "path");
        const auto isSmooth = object.exists("smooth") && toFlag(object["smooth"]);
        addFacets(object, unwrap(path, loadMesh(files_.resolve(path), isSmooth)), Vec3{});
    }
    else if (type == "copy")
    {
        expectKeys(object, {"type", "of"});
        addCopy(required(object, "of"));
    }
    else
    {
        throw SceneError(typeSetting, std::format("unknown object type \"{}\"", type));
    }
}

auto ObjectReader::addFacets(
    const Setting& object, const Mesh& mesh, std::optional<Vec3> center
) -> void
{
    const auto hasOwnMaterials =
        !mesh.materials.empty() && !object.exists("material") && !object.exists("medium");
    const auto appearance =
        hasOwnMaterials ? Appearance{} : materials_.readAppearance(object, name_);
    std::vector<std::uint32_t> ownMaterials;

    for (auto index = std::size_t{0}; hasOwnMaterials && index < mesh.materials.size(); ++index)
    {
        ownMaterials.push_back(materials_.addMeshMaterial(
            object, mesh.materials[index], std::format("{}-{}", name_, index + 1)
        ));
    }

    if (!center)
    {
        Bounds bounds;

        for (const auto& facet : mesh.facets)
        {
            bounds.grow(facet.bounds());
        }

        center = bounds.center();
    }

    const auto transform = readTransforms(object, *center);
    const auto toObject = transform.inverse();
    const auto isMirrored = transform.determinant() < 0;

    scene_.objects.push_back({
        .name = name_,
        .center = transform.point(*center),
        .source = static_cast<std::uint32_t>(geometry_.facets.size()),
        .count = static_cast<std::uint32_t>(mesh.facets.size()),
    });

    for (auto index = std::size_t{0}; index < mesh.facets.size(); ++index)
    {
        auto facet = mesh.facets[index];
        auto attributes = mesh.attributes[index];
        facet.origin = transform.point(facet.origin);
        facet.edge1 = transform.vector(facet.edge1);
        facet.edge2 = transform.vector(facet.edge2);

        for (auto& normal : attributes.normals)
        {
            normal = toObject.transposedVector(normal);
        }

        if (isMirrored)
        {
            std::swap(facet.edge1, facet.edge2);
            std::swap(attributes.normals[1], attributes.normals[2]);
            std::swap(attributes.uvs[1], attributes.uvs[2]);
        }

        attributes.material =
            hasOwnMaterials ? ownMaterials[attributes.material] : appearance.material;
        attributes.medium = appearance.medium;
        geometry_.facets.push_back(facet);
        geometry_.facetAttributes.push_back(attributes);
    }
}

auto ObjectReader::addShape(
    const Setting& object, ShapeKind kind, const Transform& toPlace, float parameter
) -> void
{
    const auto appearance = materials_.readAppearance(object, name_);
    const auto center = toVector(required(object, "center"));
    const auto toWorld = readTransforms(object, center) * Transform::translate(center) * toPlace;

    scene_.objects.push_back({
        .name = name_,
        .center = toWorld.point({}),
        .source = static_cast<std::uint32_t>(geometry_.shapes.size()),
        .isShape = true,
    });
    geometry_.shapes.push_back({
        .toWorld = toWorld,
        .toObject = toWorld.inverse(),
        .kind = kind,
        .parameter = parameter,
        .material = appearance.material,
        .medium = appearance.medium,
    });
}

auto ObjectReader::addCopy(
    const Setting& original
) -> void
{
    const auto name = toText(original);
    const auto known = std::ranges::find(scene_.objects, name, &SceneObject::name);

    if (known == scene_.objects.end())
    {
        throw SceneError(original, std::format("no object is named \"{}\"", name));
    }

    auto copy = *known;
    copy.name = name_;
    copy.isRemoved = false;
    scene_.objects.push_back(std::move(copy));
}

} // namespace raytracer
