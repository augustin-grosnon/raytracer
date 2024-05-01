/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** ImageTexture
*/

#include "ImageTexture.hpp"

namespace rtx
{
    ImageTexture::ImageTexture(const char* filename)
        // : image(filename)
    {}

    Color ImageTexture::value(double u, double v, const Point3 &p) const
    {
        // if (image.height() <= 0) return Color(0,1,1);

        // u = Interval(0,1).clamp(u);
        // v = 1.0 - Interval(0,1).clamp(v);

        // auto i = int(u * image.width());
        // auto j = int(v * image.height());
        // auto pixel = image.pixel_data(i,j);

        // auto colorScale = 1.0 / 255.0;
        // return Color(colorScale * pixel[0], colorScale * pixel[1], colorScale * pixel[2]);

        // TODO: replace by SFML sf::image

        return Color(0, 0, 0);
    }
};
