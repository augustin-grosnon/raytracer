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
    #include "Math/Math.hpp"

namespace raytracer
{
    class Matrix;

    class Vec3 {
        public:
            double e[4];

            Vec3() : e{0, 0, 0, 1} {}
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

            double w() const
            {
                return e[3];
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
                return Vec3(Math::randomDouble(), Math::randomDouble(), Math::randomDouble());
            }

            static Vec3 random(double min, double max) {
                return Vec3(Math::randomDouble(min,max), Math::randomDouble(min,max), Math::randomDouble(min,max));
            }

        private:
    };

    std::ostream &operator<<(std::ostream &out, const Vec3 &v);
    Vec3 operator+(const Vec3 &u, const Vec3 &v);
    Vec3 operator-(const Vec3 &u, const Vec3 &v);
    Vec3 operator*(const Vec3 &u, const Vec3 &v);
    Vec3 operator*(double t, const Vec3 &v);
    Vec3 operator*(const Vec3 &v, double t);
    Vec3 operator*(const Vec3 &v, const Matrix &matrix);
    Vec3 operator/(const Vec3 &v, double t);
    double dot(const Vec3 &u, const Vec3 &v);
    Vec3 cross(const Vec3 &u, const Vec3 &v);
    Vec3 unitVector(const Vec3 &v);
    Vec3 randomInUnitDisk();
    Vec3 randomInUnitSphere();
    Vec3 randomUnitVector();
    Vec3 randomOnHemisphere(const Vec3 &normal);
    Vec3 reflect(const Vec3 &v, const Vec3 &n);
    Vec3 refract(const Vec3& uv, const Vec3& n, double etaiOverEtat);
    Vec3 randomCosineDirection();

    using Point3 = Vec3;
};

#endif /* !VEC3_HPP_ */
