/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** ImageTexture
*/

#include "ImageTexture.hpp"

namespace rtx
{
    ImageTexture::ImageTexture(const std::string &filename,
                               const double rotationAngleX,
                               const double rotationAngleY)
        : image(filename), _rotationAngleX(rotationAngleX), _rotationAngleY(rotationAngleY)
    {}

    Color ImageTexture::value(double u, double v, const Point3 &p) const
    {
        if (image.height() <= 0)
            return Color(0, 1, 1);

        u = Interval(minInterval, maxInterval).clamp(u);
        v = (float)maxInterval - Interval(minInterval, maxInterval).clamp(v);

        u += _rotationAngleX * shiftPerAngle;
        v += _rotationAngleY * shiftPerAngle;

        u = Interval(minInterval, maxInterval).overflow(u);
        v = Interval(minInterval, maxInterval).overflow(v);

        int i = int(u * image.width());
        int j = int(v * image.height());

        auto pixel = image.pixelData(i, j);

        auto colorScale = 1.0 / 255.0;
        return Color(colorScale * pixel.r, colorScale * pixel.g, colorScale * pixel.b);
    }

    void ImageTexture::setRotationAngleX(const double rotationAngleX)
    {
        _rotationAngleX = rotationAngleX;
    }

    void ImageTexture::setRotationAngleY(const double rotationAngleY)
    {
        _rotationAngleY = rotationAngleY;
    }
};
