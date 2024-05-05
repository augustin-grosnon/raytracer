/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Color.hpp.cpp
*/

#include "Color.hpp"
#include "Interval.hpp"
#include "Math/Matrix/Matrix.hpp"

namespace rtx
{
    Color::Color()
        : e{0, 0, 0, 1}
    {}

    Color::Color(double e0, double e1, double e2)
        : e{e0, e1, e2, 1}
    {}

    Color::~Color()
    {}

    double Color::r() const
    {
        return e[0];
    }

    double Color::g() const
    {
        return e[1];
    }

    double Color::b() const
    {
        return e[2];
    }

    double Color::a() const
    {
        return e[3];
    }

    Color Color::operator-() const
    {
        return Color(-e[0], -e[1], -e[2]);
    }

    double Color::operator[](int i) const
    {
        return e[i];
    }

    double &Color::operator[](int i)
    {
        return e[i];
    }

    Color &Color::operator+=(const Color &v)
    {
        e[0] += v.e[0];
        e[1] += v.e[1];
        e[2] += v.e[2];
        return *this;
    }

    Color &Color::operator*=(double t)
    {
        e[0] *= t;
        e[1] *= t;
        e[2] *= t;
        return *this;
    }

    Color &Color::operator/=(double t)
    {
        return *this *= 1 / t;
    }

    double Color::length() const
    {
        return sqrt(lengthSquared());
    }

    double Color::lengthSquared() const
    {
        return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
    }

    bool Color::nearZero() const
    {
        auto s = 1e-8;
        return (std::fabs(e[0]) < s) && (std::fabs(e[1]) < s) && (std::fabs(e[2]) < s);
    }

    Color Color::random()
    {
        return Color(Math::randomDouble(), Math::randomDouble(), Math::randomDouble());
    }

    Color Color::random(double min, double max)
    {
        return Color(Math::randomDouble(min,max), Math::randomDouble(min,max), Math::randomDouble(min,max));
    }

    std::ostream &operator<<(std::ostream &out, const Color &v)
    {
        return out << v.e[0] << ' ' << v.e[1] << ' ' << v.e[2];
    }

    Color operator+(const Color &u, const Color &v)
    {
        return Color(u.e[0] + v.e[0], u.e[1] + v.e[1], u.e[2] + v.e[2]);
    }

    Color operator+(const Color &u, const Vec3 &v)
    {
        return Color(u.e[0] + v.e[0], u.e[1] + v.e[1], u.e[2] + v.e[2]);
    }

    Color operator-(const Color &u, const Color &v)
    {
        return Color(u.e[0] - v.e[0], u.e[1] - v.e[1], u.e[2] - v.e[2]);
    }

    Color operator-(const Color &u, const Vec3 &v)
    {
        return Color(u.e[0] - v.e[0], u.e[1] - v.e[1], u.e[2] - v.e[2]);
    }

    Color operator*(const Color &u, const Color &v)
    {
        return Color(u.e[0] * v.e[0], u.e[1] * v.e[1], u.e[2] * v.e[2]);
    }

    Color operator*(const Color &u, const Vec3 &v)
    {
        return Color(u.e[0] * v.e[0], u.e[1] * v.e[1], u.e[2] * v.e[2]);
    }

    Color operator*(double t, const Color &v)
    {
        return Color(t*v.e[0], t*v.e[1], t*v.e[2]);
    }

    Color operator*(const Color &v, double t)
    {
        return t * v;
    }

    Color operator*(const Color &v, const Matrix &m)
    {
        Color result;

        result[0] = v.r() * m.data[0][0] + v.g() * m.data[1][0] + v.b() * m.data[2][0] + v.a() * m.data[3][0];
        result[1] = v.r() * m.data[0][1] + v.g() * m.data[1][1] + v.b() * m.data[2][1] + v.a() * m.data[3][1];
        result[2] = v.r() * m.data[0][2] + v.g() * m.data[1][2] + v.b() * m.data[2][2] + v.a() * m.data[3][2];
        result[3] = v.r() * m.data[0][0] + v.g() * m.data[1][3] + v.b() * m.data[2][3] + v.a() * m.data[3][3];
        return result;
    }

    Color operator/(const Color &v, double t)
    {
        return (1/t) * v;
    }

    double Color::linearToGamma(double linearComponent)
    {
        if (linearComponent > 0)
            return sqrt(linearComponent);
        return 0;
    }

    void Color::writeColor(std::ostream &out, const Color &pixelColor)
    {
        double r = pixelColor.r();
        double g = pixelColor.g();
        double b = pixelColor.b();

        if (r != r)
            r = 0.0;
        if (g != g)
            g = 0.0;
        if (b != b)
            b = 0.0;

        r = linearToGamma(r);
        g = linearToGamma(g);
        b = linearToGamma(b);

        static const Interval intensity(0.000, 0.999);

        int rbyte = int(256 * intensity.clamp(r));
        int gbyte = int(256 * intensity.clamp(g));
        int bbyte = int(256 * intensity.clamp(b));

        out << rbyte << ' ' << gbyte << ' ' << bbyte << '\n';
    }
};
