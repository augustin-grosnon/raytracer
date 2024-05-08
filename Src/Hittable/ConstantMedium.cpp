/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** ConstantMedium
*/

#include "ConstantMedium.hpp"
#include "Isotropic.hpp"
#include "Factory.hpp"

namespace rtx
{
    ConstantMedium::ConstantMedium(std::shared_ptr<Hittable> boundary, double density, std::shared_ptr<Texture> tex)
    : boundary(boundary), negInvDensity(-1/density),
        phaseFunction(createMaterial<Isotropic>(tex))
    {}

    ConstantMedium::ConstantMedium(std::shared_ptr<Hittable> boundary, double density, const Color &albedo)
    : boundary(boundary), negInvDensity(-1/density),
        phaseFunction(createMaterial<Isotropic>(albedo))
    {}

    bool ConstantMedium::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        const bool enableDebug = false;

        HitRecord rec1;
        HitRecord rec2;

        if (!boundary->hit(r, Interval::universe, rec1))
            return false;

        if (!boundary->hit(r, Interval(rec1.t+0.0001, Math::infinity), rec2))
            return false;

        if (rec1.t < rayT.min) rec1.t = rayT.min;
        if (rec2.t > rayT.max) rec2.t = rayT.max;

        if (rec1.t >= rec2.t)
            return false;

        if (rec1.t < 0)
            rec1.t = 0;

        auto rayLength = r.direction().length();
        auto distanceInsideBoundary = (rec2.t - rec1.t) * rayLength;
        auto hitDistance = negInvDensity * log(Math::randomDouble());

        if (hitDistance > distanceInsideBoundary)
            return false;

        rec.t = rec1.t + hitDistance / rayLength;
        rec.p = r.at(rec.t);

        rec.normal = Vec3(1,0,0);
        rec.frontFace = true;
        rec.mat = phaseFunction;

        return true;
    }

    Aabb ConstantMedium::boundingBox() const
    {
        return boundary->boundingBox();
    }

    double ConstantMedium::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        const Aabb& bbox = boundary->boundingBox();

        double volume = bbox.x.size() * bbox.y.size() * bbox.z.size();

        return 1.0 / volume;
    }

    Vec3 ConstantMedium::random(const Point3 &origin) const
    {
        const Aabb& bbox = boundary->boundingBox();

        Point3 minCorner = Point3(bbox.x.min, bbox.y.min, bbox.z.min);
        Point3 maxCorner = Point3(bbox.x.max, bbox.y.max, bbox.z.max);

        double x = Math::randomDouble(minCorner.x(), maxCorner.x());
        double y = Math::randomDouble(minCorner.y(), maxCorner.y());
        double z = Math::randomDouble(minCorner.z(), maxCorner.z());

        return Vec3(x, y, z);
    }
}
