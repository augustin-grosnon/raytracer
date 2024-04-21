/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Ray.cpp
*/

#include "../includes/Ray.hpp"

namespace RayTracer {
    Ray::Ray() {}

    Ray::Ray(Math::Point3D origin, Math::Vector3D direction)
        : _origin(origin), _direction(direction) {}

    Ray::~Ray() {}

    Math::Point3D Ray::at(double t) const
    {
        return _origin + _direction * t;
    }
}
