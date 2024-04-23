/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Image.hpp
*/

#ifndef BOOTSTRAP_RAYTRACER_IMAGE_HPP
    #define BOOTSTRAP_RAYTRACER_IMAGE_HPP
    #include <iostream>
    #include "Color.hpp"
    #include "Ray.hpp"

static double hit_sphere(const Math::Point3D &center, double radius, const RayTracer::Ray &r)
{
    Math::Point3D temp = center - r.getOrigin();        // it's a vector but there's a problem of vector/point
    Math::Vector3D oc(temp.x(), temp.y(), temp.z());    // compatibility with operator overloading
    auto a = r.getDirection().dot(r.getDirection());
    auto b = -2.0 * r.getDirection().dot(oc);
    auto c = oc.dot(oc) - radius * radius;
    auto discriminant = b * b - 4 * a * c;

    if (discriminant < 0)
        return -1.0;
    return (-b - std::sqrt(discriminant)) / (2.0 * a);
}

static Color ray_color(const RayTracer::Ray &r)
{
    double t = hit_sphere(Math::Point3D(0, 0, -1), 0.5, r);
    if (t > 0.0) {
        Math::Point3D N = (r.at(t) - Math::Vector3D(0, 0, -1)).unitVector(); // vector/point compat problem
        return 0.5 * Color(N.x() + 1, N.y() + 1, N.z() + 1);
    }

    Math::Vector3D unitDirection(r.getDirection());
    double a = 0.5 * (unitDirection.y() + 1.0);
    return (1.0 - a) * Color(1.0, 1.0, 1.0) + a * Color(0.5, 0.7, 1.0);
}

class Image {
public:
    Image(int width,
          double aspectRatio = 16 / 9,
          double focalLength = 1.0,
          double viewportHeight = 2.0);
    ~Image();

    int getWidth() const { return _width; }
    int getHeight() const { return _height; }
    double getAspectRatio() const { return _aspectRatio; }
    double getFocalLength() const { return _focalLength; }
    Math::Vector3D getPixelDeltaU() const { return _pixelDeltaU; }
    Math::Vector3D getPixelDeltaV() const { return _pixelDeltaV; }
    Math::Point3D getCameraCenter() const { return _cameraCenter; }
    Math::Point3D getPixel00_loc() const { return _pixel00_loc; }

private:
    int _width;
    int _height;
    double _aspectRatio;
    double _focalLength;

    double _viewportWidth;
    double _viewportHeight;
    Math::Vector3D _viewportU;
    Math::Vector3D _viewportV;
    Math::Point3D _viewportUpperLeft;

    Math::Point3D _cameraCenter;

    Math::Vector3D _pixelDeltaU;
    Math::Vector3D _pixelDeltaV;

    Math::Point3D _pixel00_loc;
};

inline std::ostream &operator<<(std::ostream &stream, const Image &image)
{
    stream << "P3\n" << image.getWidth() << " " << image.getHeight() << std::endl << "255" << std::endl;

    for (int j = 0; j < image.getHeight(); j++) {
        std::clog << "\rScanlines remaining: " << (image.getHeight() - j) << " " << std::flush;
        for (int i = 0; i < image.getWidth(); i++) {
            //Color pixelColor(double(i) / (image.getWidth() - 1), double(j) / (image.getHeight() - 1), 0);
            Math::Point3D pixelCenter = image.getPixel00_loc() +
                    (image.getPixelDeltaU() * i) + (image.getPixelDeltaV() * j);
            Math::Point3D rayDirection = pixelCenter - image.getCameraCenter(); // TODO: should be Vector3D
            RayTracer::Ray r(image.getCameraCenter(),
                             Math::Vector3D(rayDirection.x(), rayDirection.y(), rayDirection.z()));
            Color pixelColor = ray_color(r);
            stream << pixelColor;
        }
    }
    std::clog << "\rDone." << std::endl;
    return stream;
}

#endif //BOOTSTRAP_RAYTRACER_IMAGE_HPP
