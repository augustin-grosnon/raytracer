/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** NoiseTexture
*/

#include "NoiseTexture.hpp"

namespace rtx
{
    NoiseTexture::NoiseTexture(double scale)
        : scale(scale)
    {}

    Color NoiseTexture::value(double u, double v, const Point3 &p) const
    {
        // ? three different perlin texture kind

        // return Color(1, 1, 1) * 0.5 * (1.0 + noise.noise(scale * p));
        // return Color(1, 1, 1) * noise.turb(p, 7);
        return Color(0.5, 0.5, 0.5) * (1 + sin(scale * p.z() + 10 * noise.turb(p, 7)));
    }
};
