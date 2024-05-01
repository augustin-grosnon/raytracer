/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** RotateY
*/

#include "RotateY.hpp"
#include "HitRecord.hpp"

namespace raytracer
{
    RotateY::RotateY(std::shared_ptr<Hittable> object, double angle)
        : object(object)
    {
        auto radians = Math::degreesToRadians(angle);
        sinTheta = sin(radians);
        cosTheta = cos(radians);
        bbox = object->boundingBox();

        Point3 min( Math::infinity,  Math::infinity,  Math::infinity);
        Point3 max(-Math::infinity, -Math::infinity, -Math::infinity);

        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                for (int k = 0; k < 2; k++) {
                    auto x = i*bbox.x.max + (1-i)*bbox.x.min;
                    auto y = j*bbox.y.max + (1-j)*bbox.y.min;
                    auto z = k*bbox.z.max + (1-k)*bbox.z.min;

                    auto newx =  cosTheta*x + sinTheta*z;
                    auto newz = -sinTheta*x + cosTheta*z;

                    Vec3 tester(newx, y, newz);

                    for (int c = 0; c < 3; c++) {
                        min[c] = fmin(min[c], tester[c]);
                        max[c] = fmax(max[c], tester[c]);
                    }
                }
            }
        }

        bbox = Aabb(min, max);
    }

    bool RotateY::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        auto origin = r.origin();
        auto direction = r.direction();

        origin[0] = cosTheta*r.origin()[0] - sinTheta*r.origin()[2];
        origin[2] = sinTheta*r.origin()[0] + cosTheta*r.origin()[2];

        direction[0] = cosTheta*r.direction()[0] - sinTheta*r.direction()[2];
        direction[2] = sinTheta*r.direction()[0] + cosTheta*r.direction()[2];

        Ray rotated_r(origin, direction, r.time());

        if (!object->hit(rotated_r, rayT, rec))
            return false;

        auto p = rec.p;
        p[0] =  cosTheta*rec.p[0] + sinTheta*rec.p[2];
        p[2] = -sinTheta*rec.p[0] + cosTheta*rec.p[2];

        auto normal = rec.normal;
        normal[0] =  cosTheta*rec.normal[0] + sinTheta*rec.normal[2];
        normal[2] = -sinTheta*rec.normal[0] + cosTheta*rec.normal[2];

        rec.p = p;
        rec.normal = normal;

        return true;
    }

    Aabb RotateY::boundingBox() const
    {
        return bbox;
    }

    double RotateY::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return object->pdfValue(rotate(origin), rotate(direction));
    }

    Vec3 RotateY::random(const Point3 &origin) const
    {
        return object->random(rotate(origin));
    }

    Point3 RotateY::rotate(const Point3 &p) const
    {
        double x =  cosTheta*p.x() + sinTheta*p.z();
        double z = -sinTheta*p.x() + cosTheta*p.z();
        return Point3(x, p.y(), z);
    }

    // Vec3 rotate(const Vec3 &v) const
    // {
    //     double x =  cosTheta*v.x() + sinTheta*v.z();
    //     double z = -sinTheta*v.x() + cosTheta*v.z();
    //     return Vec3(x, v.y(), z);
    // }
};
