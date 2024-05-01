/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Translate
*/

#include "Translate.hpp"
#include "HitRecord.hpp"

namespace raytracer
{
    Translate::Translate(std::shared_ptr<Hittable> object, const Vec3 &offset)
        : object(object), offset(offset)
    {
        bbox = object->boundingBox() + offset;
    }

    bool Translate::hit(const Ray &r, Interval ray_t, HitRecord &rec) const
    {
        Ray offsetR(r.origin() - offset, r.direction(), r.time());

        if (!object->hit(offsetR, ray_t, rec))
            return false;

        rec.p += offset;

        return true;
    }

    Aabb Translate::boundingBox() const
    {
        return bbox;
    }

    double Translate::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return object->pdfValue(origin - offset, direction);
    }

    Vec3 Translate::random(const Point3 &origin) const
    {
        return object->random(origin - offset);
    }
};
