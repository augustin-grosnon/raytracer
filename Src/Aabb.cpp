/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Aabb.cpp
*/

#include "Aabb.hpp"

const Aabb Aabb::empty    = Aabb(Interval::empty,    Interval::empty,    Interval::empty);
const Aabb Aabb::universe = Aabb(Interval::universe, Interval::universe, Interval::universe);

Aabb operator+(const Aabb &bbox, const Vec3 &offset)
{
    return Aabb(bbox.x + offset.x(), bbox.y + offset.y(), bbox.z + offset.z());
}

Aabb operator+(const Vec3 &offset, const Aabb &bbox)
{
    return bbox + offset;
}
