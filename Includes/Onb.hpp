/*
** EPITECH PROJECT, 2024
** raytracerPreparations++
** File description:
** Onb
*/

#ifndef ONB_HPP_
    #define ONB_HPP_
    #include "Math/Math.hpp"

namespace raytracer
{
    class Onb {
        public:
            Onb() {}


            Vec3 operator[](int i) const { return axis[i]; }
            Vec3 &operator[](int i) { return axis[i]; }

            Vec3 u() const { return axis[0]; }
            Vec3 v() const { return axis[1]; }
            Vec3 w() const { return axis[2]; }

            Vec3 local(double a, double b, double c) const {
                return a*u() + b*v() + c*w();
            }

            Vec3 local(const Vec3 &a) const {
                return a.x()*u() + a.y()*v() + a.z()*w();
            }

            void buildFromW(const Vec3 &w) {
                Vec3 unit_w = unitVector(w);
                Vec3 a = (fabs(unit_w.x()) > 0.9) ? Vec3(0,1,0) : Vec3(1,0,0);
                Vec3 v = unitVector(cross(unit_w, a));
                Vec3 u = cross(unit_w, v);
                axis[0] = u;
                axis[1] = v;
                axis[2] = unit_w;
            }

        private:
            Vec3 axis[3];
    };
};

#endif /* !ONB_HPP_ */
