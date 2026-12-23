#include "raytracer/Scene/Waves.hpp"

#include "raytracer/Math/Circle.hpp"
#include "raytracer/Math/Sampler.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

namespace raytracer
{

namespace
{

constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto mostCells = 512;
constexpr auto cellsPerWave = 28.0F;

struct Wave
{
    Vec2 slope;
    float height = 0;
    float start = 0;
};

struct Vertex
{
    Vec3 point;
    Vec3 normal;
};

class Water
{
public:

    Water(
        const Waves& waves, float cell
    )
    {
        const auto shortest = std::clamp(4 * cell / waves.length, 1.0F / 7, 1.0F);
        auto squares = 0.0F;

        for (auto index = std::size_t{0}; index < waves_.size(); ++index)
        {
            Sampler sampler(
                static_cast<std::uint32_t>(waves.seed), static_cast<std::uint32_t>(index)
            );
            const auto part = (static_cast<float>(index) + sampler.nextIndependent()) /
                              static_cast<float>(waves_.size());
            const auto length = waves.length * std::pow(shortest, part);
            const auto spread = sampler.nextIndependent() - sampler.nextIndependent();
            const auto direction = pointOnCircle(1 + (0.07F + (0.3F * spread)));
            const auto height = std::pow(length / waves.length, 1.5F);
            waves_[index] = {
                .slope = {.x = direction.x * 2 * pi / length, .y = direction.y * 2 * pi / length},
                .height = height,
                .start = 2 * pi * sampler.nextIndependent(),
            };
            squares += height * height / 2;
        }

        // * the usual height of waves is 4 standard deviations.
        const auto scale = waves.height / (4 * std::sqrt(squares));

        for (auto& wave : waves_)
        {
            wave.height *= scale;
        }
    }

    [[nodiscard]] auto at(
        const Vec3& rest
    ) const -> Vertex
    {
        auto height = 0.0F;
        Vec2 slope;

        for (const auto& wave : waves_)
        {
            const auto phase = (wave.slope.x * rest.x) + (wave.slope.y * rest.z) + wave.start;
            const auto rise = wave.height * std::cos(phase);
            height += wave.height * std::sin(phase);
            slope.x += wave.slope.x * rise;
            slope.y += wave.slope.y * rise;
        }

        return {
            .point = {rest.x, rest.y + height, rest.z},
            .normal = normalize({-slope.x, 1, -slope.y}),
        };
    }

private:

    std::array<Wave, 48> waves_{};
};

auto cellsAlong(
    float side, float length
) -> int
{
    return static_cast<int>(std::clamp(side / length * cellsPerWave, 1.0F, float{mostCells}));
}

} // namespace

auto wavesMesh(
    const Vec3& from, const Vec3& to, const Waves& waves
) -> Mesh
{
    const auto lower = minimum(from, to);
    const auto upper = maximum(from, to);
    const auto size = upper - lower;
    const auto columns = cellsAlong(size.x, waves.length);
    const auto rows = cellsAlong(size.z, waves.length);
    const auto cell =
        std::max(size.x / static_cast<float>(columns), size.z / static_cast<float>(rows));
    const Water water(waves, cell);
    std::vector<Vertex> vertices;

    for (auto row = 0; row <= rows; ++row)
    {
        for (auto column = 0; column <= columns; ++column)
        {
            vertices.push_back(water.at({
                lower.x + (size.x * static_cast<float>(column) / static_cast<float>(columns)),
                upper.y,
                lower.z + (size.z * static_cast<float>(row) / static_cast<float>(rows)),
            }));
        }
    }

    const auto at = [&](int column, int row) -> const Vertex& {
        return vertices
            [(static_cast<std::size_t>(row) * static_cast<std::size_t>(columns + 1)) +
             static_cast<std::size_t>(column)];
    };

    Mesh mesh;
    const auto add = [&](const Vertex& a, const Vertex& b, const Vertex& c) -> void {
        mesh.facets.push_back(
            {.origin = a.point, .edge1 = b.point - a.point, .edge2 = c.point - a.point}
        );
        mesh.attributes.push_back({.normals = {a.normal, b.normal, c.normal}});
    };
    const auto addSide = [&](const Vertex& left, const Vertex& right) -> void {
        const auto down = [&](const Vertex& vertex) -> Vertex {
            return {.point = {vertex.point.x, lower.y, vertex.point.z}, .normal = {}};
        };
        const Vertex topLeft{.point = left.point, .normal = {}};
        const Vertex topRight{.point = right.point, .normal = {}};
        add(down(left), down(right), topRight);
        add(down(left), topRight, topLeft);
    };

    for (auto row = 0; row < rows; ++row)
    {
        for (auto column = 0; column < columns; ++column)
        {
            add(at(column, row), at(column, row + 1), at(column + 1, row));
            add(at(column + 1, row), at(column, row + 1), at(column + 1, row + 1));
        }

        addSide(at(0, row), at(0, row + 1));
        addSide(at(columns, row + 1), at(columns, row));
    }

    for (auto column = 0; column < columns; ++column)
    {
        addSide(at(column, rows), at(column + 1, rows));
        addSide(at(column + 1, 0), at(column, 0));
    }

    mesh.facets.push_back(
        {.origin = lower, .edge1 = {size.x, 0, 0}, .edge2 = {0, 0, size.z}, .kind = FacetKind::Quad}
    );
    mesh.attributes.emplace_back();
    return mesh;
}

} // namespace raytracer
