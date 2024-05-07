/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Interval.cpp
*/

#include "../Includes/Interval.hpp"

namespace rtx
{
    const Interval Interval::empty = Interval(+Math::infinity, -Math::infinity);
    const Interval Interval::universe = Interval(-Math::infinity, +Math::infinity);

    Interval operator+(const Interval &ival, double displacement)
    {
        return Interval(ival.min + displacement, ival.max + displacement);
    }

    Interval operator+(double displacement, const Interval &ival)
    {
        return ival + displacement;
    }

    Interval::Interval()
        : min(+Math::infinity), max(-Math::infinity) {}

    Interval::Interval(double min, double max)
        : min(min), max(max) {}

    Interval::Interval(const Interval &a, const Interval &b)
    {
        min = a.min <= b.min ? a.min : b.min;
        max = a.max >= b.max ? a.max : b.max;
    }

    double Interval::size() const
    {
        return max - min;
    }

    bool Interval::contains(double x) const
    {
        return min <= x && x <= max;
    }

    bool Interval::surrounds(double x) const
    {
        return min < x && x < max;
    }

    double Interval::clamp(double x) const
    {
        if (x < min)
            return min;
        if (x > max)
            return max;
        return x;
    }

    double Interval::overflow(double x) const
    {
        if (x < min)
            return max - std::abs(x);
        if (x > max)
            return x - max;
        return x;
    }

    Interval Interval::expand(double delta) const
    {
        auto padding = delta / 2;
        return Interval(min - padding, max + padding);
    }
};
