/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** SfmlImage
*/

#include "SfmlImage.hpp"

namespace rtx
{
    SfmlImage::SfmlImage(const std::string &imageFilename)
    {
        if (!load(imageFilename))
            std::cerr << "ERROR: Could not load image file '" << imageFilename << "'.\n";
    }

    bool SfmlImage::load(const std::string &imageFilename)
    {
        if (!image.loadFromFile(imageFilename)) {
            std::cerr << "ERROR: Could not load image file '" << imageFilename << "'.\n";
            return false;
        }
        return true;
    }

    int SfmlImage::width() const
    {
        return image.getSize().x;
    }

    int SfmlImage::height() const
    {
        return image.getSize().y;
    }

    // const sf::Color &SfmlImage::pixelData(int x, int y) const
    sf::Color SfmlImage::pixelData(int x, int y) const
    {
        static sf::Color magenta(255, 0, 255);
        int clampedX = std::clamp(x, 0, width() - 1);
        int clampedY = std::clamp(y, 0, height() - 1);
        return image.getPixel(clampedX, clampedY);
    }
};
