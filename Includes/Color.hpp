/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Color
*/

#ifndef COLOR_HPP_
    #define COLOR_HPP_
    #include "Vec3.hpp"

namespace rtx
{
    using Color = Vec3; // TODO: bad practice, create a Color class

    double linearToGamma(double linearComponent);
    void writeColor(std::ostream &out, const Color &pixelColor);
};

#endif /* !COLOR_HPP_ */
