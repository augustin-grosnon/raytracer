/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** RtwImage
*/

#ifndef RTWIMAGE_HPP_
    #define RTWIMAGE_HPP_

#ifdef _MSC_VER
    #pragma warning (push, 0)
#endif

    #include "stb_image.hpp"
    #include <cstdlib>
    #include <iostream>

// TODO: delete, replace by SFML sf::image

namespace rtx
{
    class RtwImage {
    public:
        RtwImage() {}

        RtwImage(const char* image_filename) {
            auto filename = std::string(image_filename);
            auto imagedir = getenv("RTW_IMAGES");

            if (imagedir && load(std::string(imagedir) + "/" + image_filename)) return;
            if (load(filename)) return;
            if (load("Images/" + filename)) return;
            if (load("../Images/" + filename)) return;
            if (load("../../Images/" + filename)) return;
            if (load("../../../Images/" + filename)) return;
            if (load("../../../../Images/" + filename)) return;
            if (load("../../../../../Images/" + filename)) return;
            if (load("../../../../../../Images/" + filename)) return;

            std::cerr << "ERROR: Could not load image file '" << image_filename << "'.\n";
        }

        ~RtwImage() {
            delete[] bdata;
        }

        bool load(const std::string& filename) {
            auto n = bytes_per_pixel;
            std::clog << "filename = " << filename << std::endl;
            fdata = stbi_loadf(filename.c_str(), &image_width, &image_height, &n, bytes_per_pixel);
            if (fdata == nullptr) return false;

            bytes_per_scanline = image_width * bytes_per_pixel;
            convert_to_bytes();
            return true;
        }

        int width()  const { return (fdata == nullptr) ? 0 : image_width; }
        int height() const { return (fdata == nullptr) ? 0 : image_height; }

        const unsigned char* pixel_data(int x, int y) const {
            static unsigned char magenta[] = { 255, 0, 255 };
            if (bdata == nullptr) return magenta;

            x = clamp(x, 0, image_width);
            y = clamp(y, 0, image_height);

            return bdata + y*bytes_per_scanline + x*bytes_per_pixel;
        }

    private:
        const int      bytes_per_pixel = 3;
        float         *fdata = nullptr;
        unsigned char *bdata = nullptr;
        int            image_width = 0;
        int            image_height = 0;
        int            bytes_per_scanline = 0;

        static int clamp(int x, int low, int high) {
            if (x < low) return low;
            if (x < high) return x;
            return high - 1;
        }

        static unsigned char floatToByte(float value) {
            if (value <= 0.0)
                return 0;
            if (1.0 <= value)
                return 255;
            return static_cast< unsigned char >(256.0 * value);
        }

        void convert_to_bytes() {
            int total_bytes = image_width * image_height * bytes_per_pixel;
            bdata = new unsigned char[total_bytes];

            auto *bptr = bdata;
            auto *fptr = fdata;
            for (auto i=0; i < total_bytes; i++, fptr++, bptr++)
                *bptr = floatToByte(*fptr);
        }
    };
};

#ifdef _MSC_VER
    #pragma warning (pop)
#endif

#endif /* !RTWIMAGE_HPP_ */
