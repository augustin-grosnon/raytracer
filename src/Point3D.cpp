/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Point3D.cpp
*/

#include "../includes/Point3D.hpp"

namespace Math {
    Point3D::Point3D()
            : _x(0), _y(0), _z(0) {}

    Point3D::Point3D(double x, double y, double z)
            : _x(x), _y(y), _z(z) {}

    Point3D::~Point3D() {}

    Point3D Point3D::operator-() const
    {
        return Point3D(-_x, -_y, -_z);
    }

    Point3D &Point3D::operator+=(const double t)
    {
        _x += t;
        _y += t;
        _z += t;
        return *this;
    }

    Point3D &Point3D::operator+=(const Point3D &v)
    {
        _x += v._x;
        _y += v._y;
        _z += v._z;
        return *this;
    }

    Point3D &Point3D::operator*=(const double t)
    {
        _x *= t;
        _y *= t;
        _z *= t;
        return *this;
    }

    Point3D &Point3D::operator*=(const Point3D &v)
    {
        _x *= v._x;
        _y *= v._y;
        _z *= v._z;
        return *this;
    }

    Point3D &Point3D::operator/=(const double t)
    {
        _x /= t;
        _y /= t;
        _z /= t;
        return *this;
    }

    Point3D &Point3D::operator/=(const Point3D &v)
    {
        _x /= v._x;
        _y /= v._y;
        _z /= v._z;
        return *this;
    }

    double Point3D::length() const
    {
        return std::sqrt(lengthSquared());
    }

    double Point3D::lengthSquared() const
    {
        return _x * _x + _y * _y + _z * _z;
    }

    double Point3D::dot(const Point3D &v)
    {
        return _x * v._x + _y * v._y + _z * v._z;
    }

    Point3D Point3D::cross(const Point3D &v)
    {
        return Point3D(
                _y * v._z - _z * v._y,
                _z * v._x - _x * v._z,
                _x * v._y - _y * v._x
        );
    }

    Point3D Point3D::unitVector(const Point3D &v)
    {
        return v / v.length();
    }
}
