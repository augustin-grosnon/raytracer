/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** ImageTexture
*/

#ifndef IMAGETEXTURE_HPP_
    #define IMAGETEXTURE_HPP_
    #include "Texture.hpp"
    #include "Interval.hpp"

    // TODO: use SFML (sf::image)

namespace rtx
{
    class ImageTexture : public Texture {
        public:
            ImageTexture(const char* filename);

            Color value(double u, double v, const Point3 &p) const override;

        private:
            // RtwImage image;
    };
};

#endif /* !IMAGETEXTURE_HPP_ */
