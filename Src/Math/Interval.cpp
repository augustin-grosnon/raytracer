/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Interval.cpp
*/

#include "../Includes/Interval.hpp"

namespace raytracer
{
    const Interval Interval::empty = Interval(+Math::infinity, -Math::infinity);
    const Interval Interval::universe = Interval(-Math::infinity, +Math::infinity);

    Interval operator+(const Interval &ival, double displacement) {
        return Interval(ival.min + displacement, ival.max + displacement);
    }

    Interval operator+(double displacement, const Interval &ival) {
        return ival + displacement;
}
};
