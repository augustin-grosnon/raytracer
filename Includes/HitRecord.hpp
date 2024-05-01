/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** HitRecord
*/

#ifndef HITRECORD_HPP_
    #define HITRECORD_HPP_
    #include "Math/Math.hpp"
    #include "Aabb.hpp"

namespace raytracer
{
    class Material;

    class HitRecord {
        public:
            Point3 p;
            Vec3 normal;
            std::shared_ptr<Material> mat;
            double t;
            double u;
            double v;
            bool frontFace;

            void setFaceNormal(const Ray &r, const Vec3 &outwardNormal);
    };
}

#endif /* !HITRECORD_HPP_ */
