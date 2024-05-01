/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Ray
*/

#ifndef RAY_HPP_
    #define RAY_HPP_
    #include "Vec3.hpp"

namespace raytracer
{
    class Ray {
        public:
            Ray() {};
            Ray(const Point3 &origin, const Vec3 &direction)
                : _orig(origin), _dir(direction), _tm(0) {};
            Ray(const Point3 &origin, const Vec3 &direction, double time)
                : _orig(origin), _dir(direction), _tm(time) {};

            const Point3 &origin() const {
                return _orig;
            }
            const Vec3 &direction() const {
                return _dir;
            }

            double time() const { return _tm; }

            Point3 at(double t) const {
                return _orig + t * _dir;
            }

        private:
            Point3 _orig;
            Vec3 _dir;
            double _tm;
    };
};

#endif /* !RAY_HPP_ */
