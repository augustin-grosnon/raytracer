#include "raytracer/Scene/Fractal.hpp"

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeSurface.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace raytracer
{

namespace
{

constexpr auto infinity = std::numeric_limits<float>::infinity();
constexpr auto mostSteps = 1024;
constexpr auto nudge = 2e-5F;

auto withoutZero(
    float value
) -> float
{
    constexpr auto smallest = 1e-12F;
    return std::abs(value) < smallest ? std::copysign(smallest, value) : value;
}

template <std::size_t Count>
auto fromNearest(
    const std::array<float, Count>& gaps
) -> std::array<std::size_t, Count>
{
    std::array<std::size_t, Count> order{};

    for (auto index = std::size_t{0}; index < Count; ++index)
    {
        order[index] = index;
    }

    std::ranges::sort(order, {}, [&](std::size_t index) -> float { return gaps[index]; });
    return order;
}

template <typename CellAt, typename ExitOf>
auto walk(
    float entry, float exit, const CellAt& cellAt, const ExitOf& exitOf
) -> float
{
    const auto startsInside = entry <= 0;
    auto distance = std::max(entry, 0.0F);

    if (!(distance < exit))
    {
        return infinity;
    }

    const auto isSolid = startsInside && cellAt(distance + nudge).isSolid;

    for (auto step = 0; step < mostSteps && distance + nudge < exit; ++step)
    {
        const auto cell = cellAt(distance + nudge);

        if (cell.isSolid != isSolid)
        {
            return distance;
        }

        distance = std::max(exitOf(cell), distance + nudge);
    }

    return isSolid ? exit : infinity;
}

} // namespace

MengerSponge::MengerSponge(
    int levels
)
    : levels_(levels)
    , cellsPerSide_(std::pow(3.0F, static_cast<float>(levels)))
{
}

auto MengerSponge::cellAt(
    const Vec3& place
) const -> Cell
{
    Cell cell;

    for (auto level = 0; level < levels_; ++level)
    {
        cell.size /= 3;
        const auto digit = [&](std::size_t axis) -> float {
            return std::clamp(std::floor((place[axis] - cell.lower[axis]) / cell.size), 0.0F, 2.0F);
        };
        const Vec3 digits{digit(0), digit(1), digit(2)};
        cell.lower += digits * cell.size;

        const auto middles = static_cast<int>(digits.x == 1) + static_cast<int>(digits.y == 1) +
                             static_cast<int>(digits.z == 1);

        if (middles >= 2)
        {
            cell.isSolid = false;
            break;
        }
    }

    return cell;
}

auto MengerSponge::intersect(
    const Ray& ray
) const -> float
{
    const auto speed = length(ray.direction) / 2;
    const auto origin = (ray.origin + Vec3{1}) / 2;
    const auto unit = ray.direction / (2 * speed);
    const Vec3 direction{withoutZero(unit.x), withoutZero(unit.y), withoutZero(unit.z)};
    auto entry = 0.0F;
    auto exit = infinity;

    for (auto axis = std::size_t{0}; axis < 3; ++axis)
    {
        const auto first = -origin[axis] / direction[axis];
        const auto second = (1 - origin[axis]) / direction[axis];
        entry = std::max(entry, std::min(first, second));
        exit = std::min(exit, std::max(first, second));
    }

    const auto distance = walk(
        entry,
        exit,
        [&](float at) -> Cell { return cellAt(origin + (direction * at)); },
        [&](const Cell& cell) -> float {
            auto nearest = infinity;

            for (auto axis = std::size_t{0}; axis < 3; ++axis)
            {
                const auto side = cell.lower[axis] + (direction[axis] > 0 ? cell.size : 0);
                nearest = std::min(nearest, (side - origin[axis]) / direction[axis]);
            }

            return nearest;
        }
    );

    return distance / speed;
}

auto MengerSponge::contains(
    const Vec3& point
) const -> bool
{
    return largestMagnitude(point) < 1 && cellAt((point + Vec3{1}) / 2).isSolid;
}

auto MengerSponge::surfaceAt(
    const Vec3& point
) const -> ShapeSurface
{
    constexpr std::array axes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
    const auto side = 2 / cellsPerSide_;
    std::array<float, 3> snapped{};
    std::array<float, 3> gaps{};

    for (auto axis = std::size_t{0}; axis < 3; ++axis)
    {
        snapped[axis] = (std::round((point[axis] + 1) / side) * side) - 1;
        gaps[axis] = std::abs(snapped[axis] - point[axis]);
    }

    const auto order = fromNearest(gaps);
    auto chosen = order[0];
    auto isUpward = point[chosen] > 0;

    for (const auto axis : order)
    {
        const auto probe = axes[axis] * (side * 0.1F);
        const auto isSolidAbove = contains(point + probe);

        if (isSolidAbove != contains(point - probe))
        {
            chosen = axis;
            isUpward = !isSolidAbove;
            break;
        }
    }

    const auto along = (chosen + 1) % 3;
    const auto across = (chosen + 2) % 3;
    return {
        .point = point + (axes[chosen] * (snapped[chosen] - point[chosen])),
        .normal = axes[chosen] * (isUpward ? 1.0F : -1.0F),
        .tangent = axes[along],
        .uv = {.x = (point[along] + 1) / 2, .y = (point[across] + 1) / 2},
    };
}

SierpinskiPyramid::SierpinskiPyramid(
    int levels
)
    : levels_(levels)
    , cellsPerSide_(std::pow(2.0F, static_cast<float>(levels)))
{
}

auto SierpinskiPyramid::sharesOf(
    const Vec3& point
) -> Shares
{
    Shares shares{};

    for (auto index = std::size_t{0}; index < corners.size(); ++index)
    {
        shares[index] = (1 + dot(corners[index], point)) / 4;
    }

    return shares;
}

auto SierpinskiPyramid::cellAt(
    const Shares& shares
) const -> Cell
{
    Cell cell;

    for (auto level = 0; level < levels_ && cell.isSolid; ++level)
    {
        cell.size /= 2;
        cell.isSolid = false;

        for (auto index = std::size_t{0}; index < shares.size(); ++index)
        {
            if (shares[index] - cell.lower[index] >= cell.size)
            {
                cell.lower[index] += cell.size;
                cell.isSolid = true;
                break;
            }
        }
    }

    return cell;
}

auto SierpinskiPyramid::isSolidAt(
    const Shares& shares
) const -> bool
{
    return std::ranges::min(shares) > 0 && cellAt(shares).isSolid;
}

auto SierpinskiPyramid::intersect(
    const Ray& ray
) const -> float
{
    const auto speed = length(ray.direction);
    const auto unit = ray.direction / speed;
    const auto origin = sharesOf(ray.origin);
    Shares direction{};
    auto entry = 0.0F;
    auto exit = infinity;

    for (auto index = std::size_t{0}; index < corners.size(); ++index)
    {
        direction[index] = withoutZero(dot(corners[index], unit) / 4);
        const auto crossing = -origin[index] / direction[index];

        if (direction[index] > 0)
        {
            entry = std::max(entry, crossing);
        }
        else
        {
            exit = std::min(exit, crossing);
        }
    }

    const auto distance = walk(
        entry,
        exit,
        [&](float at) -> Cell {
            Shares shares{};

            for (auto index = std::size_t{0}; index < shares.size(); ++index)
            {
                shares[index] = origin[index] + (direction[index] * at);
            }

            return cellAt(shares);
        },
        [&](const Cell& cell) -> float {
            auto nearest = infinity;

            for (auto index = std::size_t{0}; index < corners.size(); ++index)
            {
                if (direction[index] < 0 || !cell.isSolid)
                {
                    const auto side = cell.lower[index] + (direction[index] > 0 ? cell.size : 0);
                    nearest = std::min(nearest, (side - origin[index]) / direction[index]);
                }
            }

            return nearest;
        }
    );

    return distance / speed;
}

auto SierpinskiPyramid::contains(
    const Vec3& point
) const -> bool
{
    return isSolidAt(sharesOf(point));
}

auto SierpinskiPyramid::surfaceAt(
    const Vec3& point
) const -> ShapeSurface
{
    const auto shares = sharesOf(point);
    const auto side = 1 / cellsPerSide_;
    Shares shifts{};
    Shares gaps{};

    for (auto index = std::size_t{0}; index < shares.size(); ++index)
    {
        shifts[index] = (std::round(shares[index] / side) * side) - shares[index];
        gaps[index] = std::abs(shifts[index]);
    }

    const auto order = fromNearest(gaps);
    auto chosen = order[0];

    for (const auto index : order)
    {
        const auto probe = corners[index] * (side * 0.1F);

        if (contains(point + probe) && !contains(point - probe))
        {
            chosen = index;
            break;
        }
    }

    const auto& corner = corners[chosen];
    const auto along = (chosen + 1) % corners.size();
    const auto across = (chosen + 2) % corners.size();
    return {
        .point = point + (corner * (shifts[chosen] * 4 / 3)),
        .normal = -corner,
        .tangent = corners[along] - corners[across],
        .uv = {.x = shares[along], .y = shares[across]},
    };
}

} // namespace raytracer
