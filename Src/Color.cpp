/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Color.hpp.cpp
*/

#include "Color.hpp"
#include "Interval.hpp"

namespace raytracer
{
    double linearToGamma(double linearComponent)
    {
        if (linearComponent > 0)
            return sqrt(linearComponent);
        return 0;
    }

    void writeColor(std::ostream &out, const Color &pixelColor)
    {
        double r = pixelColor.x();
        double g = pixelColor.y();
        double b = pixelColor.z();

        if (r != r) r = 0.0;
        if (g != g) g = 0.0;
        if (b != b) b = 0.0;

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
