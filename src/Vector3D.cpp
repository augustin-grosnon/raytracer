/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Vector3D.cpp
*/

#include "../includes/Vector3D.hpp"

namespace Math {
    Vector3D::Vector3D()
            : _x(0), _y(0), _z(0) {}

    Vector3D::Vector3D(double x, double y, double z)
            : _x(x), _y(y), _z(z) {}

    Vector3D::~Vector3D() {}

    Vector3D Vector3D::operator-() const
    {
        return Vector3D(-_x, -_y, -_z);
    }

    Vector3D &Vector3D::operator+=(const double t)
    {
        _x += t;
        _y += t;
        _z += t;
        return *this;
    }

    Vector3D &Vector3D::operator+=(const Vector3D &v)
    {
        _x += v._x;
        _y += v._y;
        _z += v._z;
        return *this;
    }

    Vector3D &Vector3D::operator*=(const double t)
    {
        _x *= t;
        _y *= t;
        _z *= t;
        return *this;
    }

    Vector3D &Vector3D::operator*=(const Vector3D &v)
    {
        _x *= v._x;
        _y *= v._y;
        _z *= v._z;
        return *this;
    }

    Vector3D &Vector3D::operator/=(const double t)
    {
        _x /= t;
        _y /= t;
        _z /= t;
        return *this;
    }

    Vector3D &Vector3D::operator/=(const Vector3D &v)
    {
        _x /= v._x;
        _y /= v._y;
        _z /= v._z;
        return *this;
    }

    double Vector3D::length() const
    {
        return std::sqrt(lengthSquared());
    }

    double Vector3D::lengthSquared() const
    {
        return _x * _x + _y * _y + _z * _z;
    }

    double Vector3D::dot(const Vector3D &v)
    {
        return _x * v._x + _y * v._y + _z * v._z;
    }

    Vector3D Vector3D::cross(const Vector3D &v)
    {
        return Vector3D(
                _y * v._z - _z * v._y,
                _z * v._x - _x * v._z,
                _x * v._y - _y * v._x
        );
    }

    Vector3D Vector3D::unitVector(const Vector3D &v)
    {
        return v / v.length();
    }
}
