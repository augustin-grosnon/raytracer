/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Image.cpp
*/

#include "../includes/Image.hpp"

Image::Image(int width,
             double aspectRatio,
             double focalLength,
             double viewportHeight)
    : _width(width),
    _aspectRatio(aspectRatio),
    _focalLength(focalLength),
    _viewportHeight(viewportHeight)
{
    _height = int(_width / _aspectRatio);
    _height = _height < 1 ? 1 : _height;

    _viewportWidth = _viewportHeight * (double(_width) / _height);
    _cameraCenter = Math::Point3D(0, 0, 0);

    _viewportU = Math::Vector3D(_viewportWidth, 0, 0);
    _viewportV = Math::Vector3D(0, -_viewportHeight, 0);

    _pixelDeltaU = _viewportU / _width;
    _pixelDeltaV = _viewportV / _height;

    _viewportUpperLeft = _cameraCenter -
            Math::Vector3D(0, 0, _focalLength) - _viewportU / 2 - _viewportV / 2;
    _pixel00_loc = _viewportUpperLeft + (_pixelDeltaU + _pixelDeltaV) * 0.5;
}

Image::~Image() {}
