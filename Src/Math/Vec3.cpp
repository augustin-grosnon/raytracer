/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Vec3.cpp
*/

#include "Vec3.hpp"
#include "../Includes/Math/Matrix/Matrix.hpp"

namespace raytracer
{
    std::ostream &operator<<(std::ostream &out, const Vec3 &v)
    {
        return out << v.e[0] << ' ' << v.e[1] << ' ' << v.e[2];
    }

    Vec3 operator+(const Vec3 &u, const Vec3 &v)
    {
        return Vec3(u.e[0] + v.e[0], u.e[1] + v.e[1], u.e[2] + v.e[2]);
    }

    Vec3 operator-(const Vec3 &u, const Vec3 &v)
    {
        return Vec3(u.e[0] - v.e[0], u.e[1] - v.e[1], u.e[2] - v.e[2]);
    }

    Vec3 operator*(const Vec3 &u, const Vec3 &v)
    {
        return Vec3(u.e[0] * v.e[0], u.e[1] * v.e[1], u.e[2] * v.e[2]);
    }

    Vec3 operator*(double t, const Vec3 &v)
    {
        return Vec3(t*v.e[0], t*v.e[1], t*v.e[2]);
    }

    Vec3 operator*(const Vec3 &v, double t)
    {
        return t * v;
    }

    Vec3 operator*(const Vec3 &v, const Matrix &m)
    {
        Vec3 temp;

        temp[0] = v.x() * m.data[0][0] + v.y() * m.data[1][0] + v.z() * m.data[2][0] + v.w() * m.data[3][0];
        temp[1] = v.x() * m.data[0][1] + v.y() * m.data[1][1] + v.z() * m.data[2][1] + v.w() * m.data[3][1];
        temp[2] = v.x() * m.data[0][2] + v.y() * m.data[1][2] + v.z() * m.data[2][2] + v.w() * m.data[3][2];
        temp[3] = v.x() * m.data[0][0] + v.y() * m.data[1][3] + v.z() * m.data[2][3] + v.w() * m.data[3][3];
        return temp;
    }

    Vec3 operator/(const Vec3 &v, double t)
    {
        return (1/t) * v;
    }

    double dot(const Vec3 &u, const Vec3 &v)
    {
        return u.e[0] * v.e[0]
            + u.e[1] * v.e[1]
            + u.e[2] * v.e[2];
    }

    Vec3 cross(const Vec3 &u, const Vec3 &v)
    {
        return Vec3(u.e[1] * v.e[2] - u.e[2] * v.e[1],
                    u.e[2] * v.e[0] - u.e[0] * v.e[2],
                    u.e[0] * v.e[1] - u.e[1] * v.e[0]);
    }

    Vec3 unitVector(const Vec3 &v)
    {
        return v / v.length();
    }

    Vec3 randomInUnitDisk()
    {
        while (true) {
            auto p = Vec3(Math::randomDouble(-1, 1), Math::randomDouble(-1, 1), 0);
            if (p.lengthSquared() < 1)
                return p;
        }
    }

    Vec3 randomInUnitSphere()
    {
        while (true) {
            auto p = Vec3::random(-1,1);
            if (p.lengthSquared() < 1)
                return p;
        }
    }

    Vec3 randomUnitVector()
    {
        return unitVector(randomInUnitSphere());
    }

    Vec3 randomOnHemisphere(const Vec3 &normal)
    {
        Vec3 onUnitSphere = randomUnitVector();
        if (dot(onUnitSphere, normal) > 0.0)
            return onUnitSphere;
        else
            return -onUnitSphere;
    }

    Vec3 reflect(const Vec3 &v, const Vec3 &n)
    {
        return v - 2 * dot(v, n) * n;
    }

    Vec3 refract(const Vec3& uv, const Vec3& n, double etaiOverEtat)
    {
        auto cosTheta = fmin(dot(-uv, n), 1.0);
        Vec3 rOutPerp =  etaiOverEtat * (uv + cosTheta*n);
        Vec3 rOutParallel = -sqrt(fabs(1.0 - rOutPerp.lengthSquared())) * n;
        return rOutPerp + rOutParallel;
    }

    Vec3 randomCosineDirection()
    {
        auto r1 = Math::randomDouble();
        auto r2 = Math::randomDouble();

        auto phi = 2*Math::pi*r1;
        auto x = cos(phi)*sqrt(r2);
        auto y = sin(phi)*sqrt(r2);
        auto z = sqrt(1-r2);

        return Vec3(x, y, z);
    }
};
