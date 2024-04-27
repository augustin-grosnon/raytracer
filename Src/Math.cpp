/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Math.cpp
*/

#include "../Includes/Math.hpp"

double Math::degreesToRadians(double degrees)
{
    return degrees * Math::pi / 180.0;
}

double Math::randomDouble()
{
    return rand() / (RAND_MAX + 1.0);
}

double Math::randomDouble(double min, double max)
{
    return min + (max - min) * randomDouble();
}

int Math::randomInt(int min, int max)
{
    return int(randomDouble(min, max + 1));
}

const double Math::infinity = std::numeric_limits<double>::infinity();
const double Math::pi = 3.1415926535897932385;
