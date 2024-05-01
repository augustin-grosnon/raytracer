/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** CheckerTexture
*/

#include "CheckerTexture.hpp"

namespace rtx
{
    CheckerTexture::CheckerTexture(double scale, std::shared_ptr<Texture> even, std::shared_ptr<Texture> odd)
        : invScale(1.0 / scale), even(even), odd(odd) {}

    CheckerTexture::CheckerTexture(double scale, const Color &c1, const Color &c2)
        : invScale(1.0 / scale),
        even(std::make_shared<SolidColor>(c1)),
        odd(std::make_shared<SolidColor>(c2))
    {}

    Color CheckerTexture::value(double u, double v, const Point3 &p) const
    {
        auto xInteger = int(std::floor(invScale * p.x()));
        auto yInteger = int(std::floor(invScale * p.y()));
        auto zInteger = int(std::floor(invScale * p.z()));

        bool isEven = (xInteger + yInteger + zInteger) % 2 == 0;

        return isEven ? even->value(u, v, p) : odd->value(u, v, p);
    }
};
