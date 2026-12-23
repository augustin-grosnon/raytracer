#include "raytracer/Scene/PolynomialShape.hpp"

#include "raytracer/Math/Ray.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/ShapeSurface.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>

namespace raytracer
{

namespace
{

constexpr auto infinity = std::numeric_limits<float>::infinity();
constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto tangleReach = 2.2663F;
using Polynomial = std::array<float, 5>;

struct Span
{
    float from = 0;
    float to = 0;
};

auto valueOf(
    const Polynomial& p, float t
) -> float
{
    return (((((((p[4] * t) + p[3]) * t) + p[2]) * t) + p[1]) * t) + p[0];
}

auto derivativeOf(
    const Polynomial& p
) -> Polynomial
{
    return {p[1], 2 * p[2], 3 * p[3], 4 * p[4], 0};
}

auto rootBetween(
    const Polynomial& polynomial, const Polynomial& derivative, const Span& span
) -> std::optional<float>
{
    constexpr auto mostSteps = 32;
    auto [low, high] = span;
    const auto isRising = valueOf(polynomial, low) < 0;

    if (isRising == (valueOf(polynomial, high) < 0))
    {
        return std::nullopt;
    }

    auto root = (low + high) / 2;

    for (auto step = 0; step < mostSteps; ++step)
    {
        const auto value = valueOf(polynomial, root);
        ((value < 0) == isRising ? low : high) = root;

        const auto guess = root - (value / valueOf(derivative, root));
        const auto next = guess > low && guess < high ? guess : (low + high) / 2;

        if (std::abs(next - root) < 1e-7F)
        {
            return next;
        }

        root = next;
    }

    return root;
}

template <typename Accept>
auto firstRoot(
    const Polynomial& polynomial, const Span& span, const Accept& accept
) -> float
{
    struct Stops
    {
        std::array<float, 5> places{};
        std::size_t count = 0;

        auto add(
            float place
        ) -> void
        {
            places[count++] = place;
        }
    };

    const auto slope = derivativeOf(polynomial);
    const auto bend = derivativeOf(slope);
    Stops bends;
    bends.add(span.from);

    if (const auto inside = (bend[1] * bend[1]) - (4 * bend[2] * bend[0]);
        std::abs(bend[2]) > 1e-9F && inside > 0)
    {
        const auto half = std::sqrt(inside) / std::abs(2 * bend[2]);
        const auto middle = -bend[1] / (2 * bend[2]);

        for (const auto place : {middle - half, middle + half})
        {
            if (place > span.from && place < span.to)
            {
                bends.add(place);
            }
        }
    }
    else if (const auto place = -bend[0] / bend[1]; place > span.from && place < span.to)
    {
        bends.add(place);
    }

    bends.add(span.to);
    Stops turns;
    turns.add(span.from);

    for (auto index = std::size_t{1}; index < bends.count; ++index)
    {
        if (const auto turn =
                rootBetween(slope, bend, {bends.places[index - 1], bends.places[index]}))
        {
            turns.add(*turn);
        }
    }

    turns.add(span.to);

    for (auto index = std::size_t{1}; index < turns.count; ++index)
    {
        const auto root =
            rootBetween(polynomial, slope, {turns.places[index - 1], turns.places[index]});

        if (root && accept(*root))
        {
            return *root;
        }
    }

    return infinity;
}

struct Section
{
    Ray ray;
    Span span;
    float start = 0;
    float speed = 1;

    [[nodiscard]] static auto of(
        const Ray& ray, const Vec3& reach
    ) -> std::optional<Section>
    {
        const auto speed = length(ray.direction);
        const auto direction = ray.direction / speed;
        const auto start = -dot(ray.origin, direction);
        const auto origin = ray.origin + (direction * start);
        Span span{.from = -start, .to = infinity};

        for (auto axis = std::size_t{0}; axis < 3; ++axis)
        {
            if (direction[axis] == 0)
            {
                if (std::abs(origin[axis]) > reach[axis])
                {
                    return std::nullopt;
                }

                continue;
            }

            const auto middle = -origin[axis] / direction[axis];
            const auto half = std::abs(reach[axis] / direction[axis]);
            span.from = std::max(span.from, middle - half);
            span.to = std::min(span.to, middle + half);
        }

        if (!(span.from < span.to))
        {
            return std::nullopt;
        }

        return Section{
            .ray = {.origin = origin, .direction = direction},
            .span = span,
            .start = start,
            .speed = speed,
        };
    }

    auto skipSurface(
        float value, const Vec3& gradient
    ) -> void
    {
        constexpr auto precision = 2e-5F;

        if (span.from == -start && std::abs(value) < 2 * precision * length(gradient))
        {
            span.from += 4 * precision;
        }
    }

    [[nodiscard]] auto distanceTo(
        float root
    ) const -> float
    {
        return (root + start) / speed;
    }
};

auto tangleValue(
    const Vec3& point
) -> float
{
    const auto part = [](float value) -> float {
        const auto squared = value * value * tangleReach * tangleReach;
        return squared * (squared - 5);
    };
    return part(point.x) + part(point.y) + part(point.z) + 11.8F;
}

auto tangleGradient(
    const Vec3& point
) -> Vec3
{
    const auto part = [](float value) -> float {
        const auto scaled = value * tangleReach;
        return scaled * ((4 * scaled * scaled) - 10) * tangleReach;
    };
    return {part(point.x), part(point.y), part(point.z)};
}

auto moebiusValue(
    const Vec3& point
) -> float
{
    const auto ring = (point.x * point.x) + (point.z * point.z);
    return (-point.z * (dot(point, point) - 1)) - (2 * point.y * (point.x + ring));
}

auto moebiusGradient(
    const Vec3& point
) -> Vec3
{
    const auto& [x, y, z] = point;
    return {
        (-2 * x * z) - (2 * y * (1 + (2 * x))),
        (-2 * y * z) - (2 * (x + (x * x) + (z * z))),
        1 - dot(point, point) - (2 * z * z) - (4 * y * z),
    };
}

struct RibbonPlace
{
    float angle = 0;
    float across = 0;
    float gap = 0;

    // * the same equation also draws the line of the opposite side of the circle.
    float gapToOpposite = 0;

    [[nodiscard]] static auto of(
        const Vec3& point
    ) -> RibbonPlace
    {
        const auto angle = std::atan2(-point.z, point.x);
        const auto cosine = std::cos(angle / 2);
        const auto sine = std::sin(angle / 2);
        const auto out = std::sqrt((point.x * point.x) + (point.z * point.z)) - 1;

        return {
            .angle = angle,
            .across = (out * cosine) + (point.y * sine),
            .gap = std::abs((point.y * cosine) - (out * sine)),
            .gapToOpposite = std::abs((point.y * sine) - ((out + 2) * cosine)),
        };
    }
};

} // namespace

auto tanglecube::intersect(
    const Ray& ray
) -> float
{
    auto section = Section::of(ray, Vec3{1});

    if (!section)
    {
        return infinity;
    }

    const auto& [origin, direction] = section->ray;
    Polynomial polynomial{11.8F};

    for (auto axis = std::size_t{0}; axis < 3; ++axis)
    {
        const auto a = origin[axis] * tangleReach;
        const auto b = direction[axis] * tangleReach;
        polynomial[0] += a * a * ((a * a) - 5);
        polynomial[1] += a * b * ((4 * a * a) - 10);
        polynomial[2] += b * b * ((6 * a * a) - 5);
        polynomial[3] += 4 * a * b * b * b;
        polynomial[4] += b * b * b * b;
    }

    section->skipSurface(tangleValue(ray.origin), tangleGradient(ray.origin));
    return section->distanceTo(firstRoot(polynomial, section->span, [](float) -> bool {
        return true;
    }));
}

auto tanglecube::contains(
    const Vec3& point
) -> bool
{
    return tangleValue(point) < 0;
}

auto tanglecube::surfaceAt(
    const Vec3& point
) -> ShapeSurface
{
    const auto gradient = tangleGradient(point);
    return {
        .point = point - (gradient * (tangleValue(point) / dot(gradient, gradient))),
        .normal = gradient,
        .tangent = {point.z, 0, -point.x},
        .uv = {.x = (std::atan2(-point.z, point.x) + pi) / (2 * pi), .y = (point.y + 1) / 2},
    };
}

auto moebius::intersect(
    const Ray& ray, float halfWidth
) -> float
{
    const auto reach = 1 + halfWidth;
    auto section = Section::of(ray, {reach, halfWidth, reach});

    if (!section)
    {
        return infinity;
    }

    const auto& [o, d] = section->ray;
    const Vec3 squared{dot(o, o) - 1, 2 * dot(o, d), dot(d, d)};
    const Vec3 ring{
        o.x + (o.x * o.x) + (o.z * o.z),
        d.x + (2 * ((o.x * d.x) + (o.z * d.z))),
        (d.x * d.x) + (d.z * d.z),
    };
    const Polynomial polynomial{
        (-o.z * squared.x) - (2 * o.y * ring.x),
        (-o.z * squared.y) - (d.z * squared.x) - (2 * ((o.y * ring.y) + (d.y * ring.x))),
        (-o.z * squared.z) - (d.z * squared.y) - (2 * ((o.y * ring.z) + (d.y * ring.y))),
        (-d.z * squared.z) - (2 * d.y * ring.z),
        0,
    };

    if (RibbonPlace::of(ray.origin).gap < 1e-3F)
    {
        section->skipSurface(moebiusValue(ray.origin), moebiusGradient(ray.origin));
    }

    return section->distanceTo(firstRoot(polynomial, section->span, [&](float root) -> bool {
        const auto place = RibbonPlace::of(section->ray.at(root));
        return std::abs(place.across) <= halfWidth && place.gap <= place.gapToOpposite;
    }));
}

auto moebius::surfaceAt(
    const Vec3& point, float halfWidth
) -> ShapeSurface
{
    const auto gradient = moebiusGradient(point);
    const auto place = RibbonPlace::of(point);
    return {
        .point = point - (gradient * (moebiusValue(point) / dot(gradient, gradient))),
        .normal = gradient,
        .tangent = {point.z, 0, -point.x},
        .uv =
            {.x = (place.angle + pi) / (2 * pi),
             .y = std::clamp(((place.across / halfWidth) + 1) / 2, 0.0F, 1.0F)},
    };
}

} // namespace raytracer
