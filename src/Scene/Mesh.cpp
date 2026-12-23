#include "raytracer/Scene/Mesh.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Facet.hpp"
#include "raytracer/Scene/Gltf.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace raytracer
{

namespace
{

struct Corner
{
    std::size_t position = 0;
    std::optional<std::size_t> uv;
    std::optional<std::size_t> normal;
};

struct PositionHash
{
    [[nodiscard]] auto operator()(
        const Vec3& position
    ) const noexcept -> std::size_t
    {
        const std::hash<float> hash;
        return (((hash(position.x) * 31) + hash(position.y)) * 31) + hash(position.z);
    }
};

class Words
{
public:

    explicit Words(
        std::string_view line
    )
        : rest_(line)
    {
    }

    [[nodiscard]] auto next() -> std::string_view
    {
        constexpr std::string_view blanks = " \t\r";
        rest_.remove_prefix(std::min(rest_.find_first_not_of(blanks), rest_.size()));
        const auto word = rest_.substr(0, rest_.find_first_of(blanks));
        rest_.remove_prefix(word.size());
        return word;
    }

    [[nodiscard]] auto nextFloat() -> std::optional<float>
    {
        return parse<float>(next());
    }

    template <typename Number>
    [[nodiscard]] static auto parse(
        std::string_view word
    ) -> std::optional<Number>
    {
        Number value{};
        const auto* const end = std::to_address(word.end());
        const auto [stop, error] = std::from_chars(std::to_address(word.begin()), end, value);

        return error == std::errc{} && stop == end ? std::optional(value) : std::nullopt;
    }

private:

    std::string_view rest_;
};

class MeshReader
{
public:

    [[nodiscard]] auto readLine(
        std::string_view line
    ) -> bool
    {
        Words words(line);
        const auto kind = words.next();

        if (kind == "v" || kind == "vn")
        {
            const auto x = words.nextFloat();
            const auto y = words.nextFloat();
            const auto z = words.nextFloat();

            if (!x || !y || !z)
            {
                return false;
            }

            (kind == "v" ? positions_ : normals_).emplace_back(*x, *y, *z);
            return true;
        }

        if (kind == "vt")
        {
            const auto u = words.nextFloat();
            const auto v = words.nextFloat();

            if (!u)
            {
                return false;
            }

            uvs_.push_back({.x = *u, .y = v.value_or(0)});
            return true;
        }

        return kind != "f" || readFace(words);
    }

    [[nodiscard]] auto finish(
        bool isSmooth
    ) -> Mesh
    {
        if (isSmooth)
        {
            smooth();
        }

        return std::move(mesh_);
    }

private:

    [[nodiscard]] static auto resolve(
        std::string_view word, std::size_t count
    ) -> std::optional<std::size_t>
    {
        const auto index = Words::parse<std::ptrdiff_t>(word);

        if (!index || *index == 0)
        {
            return std::nullopt;
        }

        const auto position = *index > 0 ? *index - 1 : static_cast<std::ptrdiff_t>(count) + *index;

        return position >= 0 && std::cmp_less(position, count)
                   ? std::optional(static_cast<std::size_t>(position))
                   : std::nullopt;
    }

    [[nodiscard]] auto readCorner(
        std::string_view word
    ) const -> std::optional<Corner>
    {
        std::array<std::string_view, 3> parts;

        for (auto& part : parts)
        {
            part = word.substr(0, word.find('/'));
            word.remove_prefix(std::min(part.size() + 1, word.size()));
        }

        const auto position = resolve(parts[0], positions_.size());

        if (!position)
        {
            return std::nullopt;
        }

        return Corner{
            .position = *position,
            .uv = resolve(parts[1], uvs_.size()),
            .normal = resolve(parts[2], normals_.size()),
        };
    }

    [[nodiscard]] auto readFace(
        Words& words
    ) -> bool
    {
        std::vector<Corner> corners;

        for (auto word = words.next(); !word.empty(); word = words.next())
        {
            const auto corner = readCorner(word);

            if (!corner)
            {
                return false;
            }

            corners.push_back(*corner);
        }

        for (auto index = std::size_t{2}; index < corners.size(); ++index)
        {
            addTriangle({corners[0], corners[index - 1], corners[index]});
        }

        return corners.size() >= 3;
    }

    auto addTriangle(
        const std::array<Corner, 3>& corners
    ) -> void
    {
        const auto& [a, b, c] = corners;
        const auto& origin = positions_[a.position];
        FacetAttributes attributes;

        if (a.normal && b.normal && c.normal)
        {
            attributes.normals = {normals_[*a.normal], normals_[*b.normal], normals_[*c.normal]};
        }

        if (a.uv && b.uv && c.uv)
        {
            attributes.uvs = {uvs_[*a.uv], uvs_[*b.uv], uvs_[*c.uv]};
        }

        mesh_.facets.push_back({
            .origin = origin,
            .edge1 = positions_[b.position] - origin,
            .edge2 = positions_[c.position] - origin,
        });
        mesh_.attributes.push_back(attributes);
        corners_.push_back({a.position, b.position, c.position});
    }

    auto smooth() -> void
    {
        // ! Files repeat a position along seams, so sums go by position, not by index.
        std::unordered_map<Vec3, Vec3, PositionHash> sums;

        for (auto index = std::size_t{0}; index < corners_.size(); ++index)
        {
            const auto& facet = mesh_.facets[index];

            for (const auto corner : corners_[index])
            {
                sums[positions_[corner]] += cross(facet.edge1, facet.edge2);
            }
        }

        for (auto index = std::size_t{0}; index < corners_.size(); ++index)
        {
            for (auto corner = std::size_t{0}; corner < 3; ++corner)
            {
                const auto& sum = sums[positions_[corners_[index][corner]]];
                mesh_.attributes[index].normals[corner] =
                    dot(sum, sum) > 0 ? normalize(sum) : Vec3{};
            }
        }
    }

    std::vector<Vec3> positions_;
    std::vector<Vec3> normals_;
    std::vector<Vec2> uvs_;
    std::vector<std::array<std::size_t, 3>> corners_;
    Mesh mesh_;
};

} // namespace

auto loadMesh(
    const std::filesystem::path& path, bool isSmooth
) -> Result<Mesh>
{
    if (isGltf(path))
    {
        return loadGltf(path);
    }

    std::ifstream file(path, std::ios::binary);

    if (!file)
    {
        return std::unexpected(Error{std::format("Cannot read mesh {}", path.string())});
    }

    const std::string text{std::istreambuf_iterator(file), {}};
    MeshReader reader;
    std::string_view rest = text;

    for (auto number = 1; !rest.empty(); ++number)
    {
        const auto line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));

        if (!reader.readLine(line))
        {
            return std::unexpected(
                Error{std::format("{}:{}: invalid OBJ line", path.string(), number)}
            );
        }
    }

    return reader.finish(isSmooth);
}

} // namespace raytracer
