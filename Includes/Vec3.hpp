/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Vec3
*/

#ifndef VEC3_HPP_
    #define VEC3_HPP_
    #include <cmath>
    #include <iostream>

class Vec3 {
    public:
        double e[3];

        Vec3() : e{0, 0, 0} {}
        Vec3(double e0, double e1, double e2) : e{e0, e1, e2} {};
        ~Vec3() {};

        double x() const
        {
            return e[0];
        }

        double y() const
        {
            return e[1];
        }

        double z() const
        {
            return e[2];
        }

        Vec3 operator-() const
        {
            return Vec3(-e[0], -e[1], -e[2]);
        }

        double operator[](int i) const
        {
            return e[i];
        }

        double &operator[](int i)
        {
            return e[i];
        }

        Vec3 &operator+=(const Vec3 &v)
        {
            e[0] += v.e[0];
            e[1] += v.e[1];
            e[2] += v.e[2];
            return *this;
        }

        Vec3 &operator*=(double t)
        {
            e[0] *= t;
            e[1] *= t;
            e[2] *= t;
            return *this;
        }

        Vec3 &operator/=(double t)
        {
            return *this *= 1 / t;
        }

        double length() const
        {
            return sqrt(lengthSquared());
        }

        double lengthSquared() const
        {
            return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
        }

        bool nearZero() const {
            auto s = 1e-8;
            return (std::fabs(e[0]) < s) && (std::fabs(e[1]) < s) && (std::fabs(e[2]) < s);
        }

        static Vec3 random() {
            return Vec3(randomDouble(), randomDouble(), randomDouble());
        }

        static Vec3 random(double min, double max) {
            return Vec3(randomDouble(min,max), randomDouble(min,max), randomDouble(min,max));
        }

    private:
};

using Point3 = Vec3;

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
        auto p = Vec3(randomDouble(-1, 1), randomDouble(-1, 1), 0);
        if (p.lengthSquared() < 1)
            return p;
    }
}

Vec3 randomInUnitSphere() {
    while (true) {
        auto p = Vec3::random(-1,1);
        if (p.lengthSquared() < 1)
            return p;
    }
}

Vec3 randomUnitVector() {
    return unitVector(randomInUnitSphere());
}

inline Vec3 randomOnHemisphere(const Vec3 &normal) {
    Vec3 onUnitSphere = randomUnitVector();
    if (dot(onUnitSphere, normal) > 0.0)
        return onUnitSphere;
    else
        return -onUnitSphere;
}

Vec3 reflect(const Vec3 &v, const Vec3 &n) {
    return v - 2 * dot(v, n) * n;
}

Vec3 refract(const Vec3& uv, const Vec3& n, double etaiOverEtat) {
    auto cosTheta = fmin(dot(-uv, n), 1.0);
    Vec3 rOutPerp =  etaiOverEtat * (uv + cosTheta*n);
    Vec3 rOutParallel = -sqrt(fabs(1.0 - rOutPerp.lengthSquared())) * n;
    return rOutPerp + rOutParallel;
}

Vec3 randomCosineDirection() {
    auto r1 = randomDouble();
    auto r2 = randomDouble();

    auto phi = 2*pi*r1;
    auto x = cos(phi)*sqrt(r2);
    auto y = sin(phi)*sqrt(r2);
    auto z = sqrt(1-r2);

    return Vec3(x, y, z);
}

#endif /* !VEC3_HPP_ */
