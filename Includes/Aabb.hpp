/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Aabb
*/

#ifndef AABB_HPP_
    #define AABB_HPP_
    #include "Math/Math.hpp"
    #include "Interval.hpp"
    #include "Vec3.hpp"
    #include "Ray.hpp"

namespace raytracer
{
    class Aabb {
        public:
            Interval x;
            Interval y;
            Interval z;

            Aabb() = default;

            Aabb(const Interval &x, const Interval &y, const Interval &z);

            Aabb(const Point3 &a, const Point3 &b);

            Aabb(const Aabb &box0, const Aabb &box1);

            const Interval &axisInterval(int n) const;

            bool hit(const Ray &r, Interval ray_t) const;

            int longestAxis();

            static const Aabb empty;
            static const Aabb universe;

        private:
            void padToMinimums();
    };

    Aabb operator+(const Aabb &bbox, const Vec3 &offset);
    Aabb operator+(const Vec3 &offset, const Aabb &bbox);
};

#endif /* !AABB_HPP_ */
