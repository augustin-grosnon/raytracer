/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** utils
*/

#ifndef UTILS_HPP_
    #define UTILS_HPP_

    #include <cmath>
    #include <cstdlib>
    #include <ctime>
    #include <iostream>
    #include <limits>
    #include <memory>

const double infinity = std::numeric_limits<double>::infinity();
const double pi = 3.1415926535897932385;

double degreesToRadians(double degrees)
{
    return degrees * pi / 180.0;
}

double randomDouble()
{
    return rand() / (RAND_MAX + 1.0);
}

double randomDouble(double min, double max)
{
    return min + (max - min) * randomDouble();
}

int randomInt(int min, int max)
{
    return int(randomDouble(min, max + 1));
}

    #include "Color.hpp"
    #include "Interval.hpp"
    #include "Ray.hpp"
    #include "Vec3.hpp"

#endif /* !UTILS_HPP_ */
