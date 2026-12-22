#include "raytracer/Scene/Facet.hpp"

#include "raytracer/Math/Bounds.hpp"
#include "raytracer/Math/Vec3.hpp"

namespace raytracer
{

auto Facet::bounds() const -> Bounds
{
    Bounds result;
    result.grow(origin);
    result.grow(origin + edge1);
    result.grow(origin + edge2);

    if (kind == FacetKind::Quad)
    {
        result.grow(origin + edge1 + edge2);
    }

    return result;
}

auto Facet::area() const -> float
{
    const auto parallelogram = length(cross(edge1, edge2));

    return kind == FacetKind::Quad ? parallelogram : parallelogram / 2;
}

} // namespace raytracer
