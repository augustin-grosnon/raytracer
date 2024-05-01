/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Texture
*/

#ifndef TEXTURE_HPP_
    #define TEXTURE_HPP_
    #include "Math/Math.hpp"
    #include "Color.hpp"
    #include "Perlin.hpp"
    #include "RtwImage.hpp"

namespace raytracer
{
    class Texture {
        public:
            virtual ~Texture() = default;

            virtual Color value(double u, double v, const Point3 &p) const = 0;
    };

    class SolidColor : public Texture {
        public:
            SolidColor(const Color &albedo) : albedo(albedo) {}

            SolidColor(double red, double green, double blue) : SolidColor(Color(red, green, blue)) {}

            Color value(double u, double v, const Point3 &p) const override {
                return albedo;
            }

        private:
            Color albedo;
    };

    class CheckerTexture : public Texture {
        public:
            CheckerTexture(double scale, std::shared_ptr<Texture> even, std::shared_ptr<Texture> odd)
            : inv_scale(1.0 / scale), even(even), odd(odd) {}

            CheckerTexture(double scale, const Color &c1, const Color &c2)
            : inv_scale(1.0 / scale),
                even(std::make_shared<SolidColor>(c1)),
                odd(std::make_shared<SolidColor>(c2))
            {}

            Color value(double u, double v, const Point3 &p) const override {
                auto xInteger = int(std::floor(inv_scale * p.x()));
                auto yInteger = int(std::floor(inv_scale * p.y()));
                auto zInteger = int(std::floor(inv_scale * p.z()));

                bool isEven = (xInteger + yInteger + zInteger) % 2 == 0;

                return isEven ? even->value(u, v, p) : odd->value(u, v, p);
            }

        private:
            double inv_scale;
            std::shared_ptr<Texture> even;
            std::shared_ptr<Texture> odd;
    };

    class ImageTexture : public Texture {
        public:
            ImageTexture(const char* filename) : image(filename) {}

            Color value(double u, double v, const Point3 &p) const override {
                if (image.height() <= 0) return Color(0,1,1);

                u = Interval(0,1).clamp(u);
                v = 1.0 - Interval(0,1).clamp(v);

                auto i = int(u * image.width());
                auto j = int(v * image.height());
                auto pixel = image.pixel_data(i,j);

                auto color_scale = 1.0 / 255.0;
                return Color(color_scale*pixel[0], color_scale*pixel[1], color_scale*pixel[2]);
            }

        private:
            RtwImage image;
    };

    class NoiseTexture : public Texture {
        public:
            NoiseTexture() {};

            NoiseTexture(double scale) : scale(scale) {}

            Color value(double u, double v, const Point3 &p) const override {
                // return Color(1, 1, 1) * 0.5 * (1.0 + noise.noise(scale * p));
                // return Color(1, 1, 1) * noise.turb(p, 7);
                return Color(0.5, 0.5, 0.5) * (1 + sin(scale * p.z() + 10 * noise.turb(p, 7)));
            }

        private:
            Perlin noise;
            double scale;
    };
};

#endif /* !TEXTURE_HPP_ */
