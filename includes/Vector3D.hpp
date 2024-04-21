/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Vector3D.hpp
*/

#ifndef BOOTSTRAP_RAYTRACER_VECTOR3D_HPP
    #define BOOTSTRAP_RAYTRACER_VECTOR3D_HPP
    #include <iostream>
    #include <cmath>
    #include "Color.hpp"

namespace Math {
    class Vector3D {
    public:
        Vector3D();
        Vector3D(double x, double y, double z);
        ~Vector3D();

        Vector3D operator-() const;
        Vector3D &operator+=(const double t);
        Vector3D &operator+=(const Vector3D &v);
        // -=
        // -=
        Vector3D &operator*=(const double t);
        Vector3D &operator*=(const Vector3D &v);
        Vector3D &operator/=(const double t);
        Vector3D &operator/=(const Vector3D &v);

        double x() const { return _x; }
        double y() const { return _y; }
        double z() const { return _z; }

        double length() const;
        double lengthSquared() const;
        double dot(const Vector3D &v);
        Vector3D cross(const Vector3D &v);
        Vector3D unitVector(const Vector3D &v);

    private:
        double _x;
        double _y;
        double _z;
    };
}

inline std::ostream &operator<<(std::ostream &stream, const Math::Vector3D &v)
{
    return stream << v.x() << " " << v.y() << " " << v.z();
}

inline Math::Vector3D operator+(const Math::Vector3D &v, const double t)
{
    return Math::Vector3D(v.x() + t, v.y() + t, v.z() + t);
}

inline Math::Vector3D operator+(const Math::Vector3D &u, const Math::Vector3D &v)
{
    return Math::Vector3D(u.x() + v.x(), u.y() + v.y(), u.z() + v.z());
}

inline Math::Vector3D operator+(const double t, const Math::Vector3D &v)
{
    return Math::Vector3D(t + v.x(), t + v.y(), t + v.z());
}

inline Math::Vector3D operator-(const Math::Vector3D &v, const double t)
{
    return Math::Vector3D(v.x() - t, v.y() - t, v.z() - t);
}

inline Math::Vector3D operator-(const double t, const Math::Vector3D &v)
{
    return Math::Vector3D(t - v.x(), t - v.y(), t - v.z());
}

inline Math::Vector3D operator-(const Math::Vector3D &u, const Math::Vector3D &v)
{
    return Math::Vector3D(u.x() - v.x(), u.y() - v.y(), u.z() - v.z());
}

inline Math::Vector3D operator*(const Math::Vector3D &v, const double t)
{
    return Math::Vector3D(v.x() * t, v.y() * t, v.z() * t);
}

inline Math::Vector3D operator*(const Math::Vector3D &u, const Math::Vector3D &v)
{
    return Math::Vector3D(u.x() * v.x(), u.y() * v.y(), u.z() * v.z());
}

inline Math::Vector3D operator*(const double t, const Math::Vector3D &v)
{
    return Math::Vector3D(t * v.x(), t * v.y(), t * v.z());
}

inline Color operator*(const Math::Vector3D &u, const Color &v)
{
    return Color(u.x() * v.getRed(), u.y() * v.getGreen(), u.z() * v.getBlue());
}

inline Math::Vector3D operator/(const Math::Vector3D &v, const double t)
{
    return Math::Vector3D(v.x() / t, v.y() / t, v.z() / t);
}

inline Math::Vector3D operator/(const Math::Vector3D &u, const Math::Vector3D &v)
{
    return Math::Vector3D(u.x() / v.x(), u.y() / v.y(), u.z() / v.z());
}

#endif //BOOTSTRAP_RAYTRACER_VECTOR3D_HPP
