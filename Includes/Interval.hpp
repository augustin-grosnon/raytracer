/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Interval
*/

#ifndef INTERVAL_HPP_
    #define INTERVAL_HPP_
    #include "Math/Math.hpp"

namespace raytracer
{
    class Interval {
        public:
            double min;
            double max;

            Interval() : min(+Math::infinity), max(-Math::infinity) {}

            Interval(double min, double max) : min(min), max(max) {}

            Interval(const Interval &a, const Interval &b) {
                min = a.min <= b.min ? a.min : b.min;
                max = a.max >= b.max ? a.max : b.max;
            }

            double size() const {
                return max - min;
            }

            bool contains(double x) const {
                return min <= x && x <= max;
            }

            bool surrounds(double x) const {
                return min < x && x < max;
            }

            double clamp(double x) const {
                if (x < min)
                    return min;
                if (x > max)
                    return max;
                return x;
            }

            Interval expand(double delta) const {
                auto padding = delta / 2;
                return Interval(min - padding, max + padding);
            }

            static const Interval empty;
            static const Interval universe;
    };

    Interval operator+(const Interval &ival, double displacement);
    Interval operator+(double displacement, const Interval &ival);
};

#endif /* !INTERVAL_HPP_ */
