/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Point3D.hpp
*/

#ifndef BOOTSTRAP_RAYTRACER_Point3D_HPP
#define BOOTSTRAP_RAYTRACER_Point3D_HPP
#include <iostream>
#include <cmath>
#include "Vector3D.hpp"

namespace Math {
    class Point3D {
    public:
        Point3D();
        Point3D(double x, double y, double z);
        ~Point3D();

        Point3D operator-() const;
        Point3D &operator+=(const double t);
        Point3D &operator+=(const Point3D &v);
        // -=
        // -=
        Point3D &operator*=(const double t);
        Point3D &operator*=(const Point3D &v);
        Point3D &operator/=(const double t);
        Point3D &operator/=(const Point3D &v);

        double x() const { return _x; }
        double y() const { return _y; }
        double z() const { return _z; }

        double length() const;
        double lengthSquared() const;
        double dot(const Point3D &v);
        Point3D cross(const Point3D &v);
        Point3D unitVector(const Point3D &v);

    private:
        double _x;
        double _y;
        double _z;
    };
}

inline std::ostream &operator<<(std::ostream &stream, const Math::Point3D &v)
{
    return stream << v.x() << " " << v.y() << " " << v.z();
}

inline Math::Point3D operator+(const Math::Point3D &v, const double t)
{
    return Math::Point3D(v.x() + t, v.y() + t, v.z() + t);
}

inline Math::Point3D operator+(const Math::Point3D &u, const Math::Vector3D &v)
{
    return Math::Point3D(u.x() + v.x(), u.y() + v.y(), u.z() + v.z());
}

inline Math::Point3D operator+(const Math::Point3D &u, const Math::Point3D &v)
{
    return Math::Point3D(u.x() + v.x(), u.y() + v.y(), u.z() + v.z());
}

inline Math::Point3D operator-(const Math::Point3D &v, const double t)
{
    return Math::Point3D(v.x() - t, v.y() - t, v.z() - t);
}

inline Math::Point3D operator-(const Math::Point3D &u, const Math::Point3D &v)
{
    return Math::Point3D(u.x() - v.x(), u.y() - v.y(), u.z() - v.z());
}

inline Math::Point3D operator-(const double t, const Math::Point3D &v)
{
    return Math::Point3D(t - v.x(), t - v.y(), t - v.z());
}

inline Math::Point3D operator-(const Math::Vector3D &u, const Math::Point3D &v)
{
    return Math::Point3D(u.x() - v.x(), u.y() - v.y(), u.z() - v.z());
}

inline Math::Point3D operator-(const Math::Point3D &u, const Math::Vector3D &v)
{
    return Math::Point3D(u.x() - v.x(), u.y() - v.y(), u.z() - v.z());
}

inline Math::Point3D operator*(const Math::Point3D &v, const double t)
{
    return Math::Point3D(v.x() * t, v.y() * t, v.z() * t);
}

inline Math::Point3D operator*(const Math::Point3D &u, const Math::Point3D &v)
{
    return Math::Point3D(u.x() * v.x(), u.y() * v.y(), u.z() * v.z());
}

inline Math::Point3D operator/(const Math::Point3D &v, const double t)
{
    return Math::Point3D(v.x() / t, v.y() / t, v.z() / t);
}

inline Math::Point3D operator/(const Math::Point3D &u, const Math::Point3D &v)
{
    return Math::Point3D(u.x() / v.x(), u.y() / v.y(), u.z() / v.z());
}

#endif //BOOTSTRAP_RAYTRACER_Point3D_HPP
