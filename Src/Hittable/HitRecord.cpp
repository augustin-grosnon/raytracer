/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** HitRecord
*/

#include "HitRecord.hpp"

namespace raytracer
{
    void HitRecord::setFaceNormal(const Ray &r, const Vec3 &outwardNormal)
    {
        frontFace = dot(r.direction(), outwardNormal) < 0;
        normal = frontFace ? outwardNormal : -outwardNormal;
    }
};
