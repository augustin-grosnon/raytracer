/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** UnlimitedCone
*/

#include "UnlimitedCone.hpp"
#include "HitRecord.hpp"
#include "Math/Matrix/Matrix.hpp"
#include "Factory.hpp"

namespace rtx
{
    UnlimitedCone::UnlimitedCone(const Point3 &center, std::shared_ptr<Material> mat) :
    _center(center), _mat(mat)
    {
    }

    bool UnlimitedCone::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Vec3 oc = r.origin() - _center;

        double a = pow(r.direction().x(), 2) - pow(r.direction().y(), 2) + pow(r.direction().z(), 2);
        double b = 2 * (r.direction().x() * oc.x() - r.direction().y() * oc.y() + r.direction().z() * oc.z());
        double c = pow(oc.x(), 2) - pow(oc.y(), 2) + pow(oc.z(), 2);
        double discriminant = pow(b, 2) - 4 * a * c;

        if (discriminant < 0)
            return false;

        double t = (-b - sqrt(discriminant)) / (2.0 * a);
        if (!rayT.surrounds(t)) {
            t = (-b + sqrt(discriminant)) / (2.0 * a);
            if (!rayT.surrounds(t))
                return false;
        }
        if (t < 0)
            return false;
        double y = r.origin().y() + t * r.direction().y();
        Vec3 hitPoint = r.at(t);
        rec._t = t;
        rec._p = hitPoint;
        rec.setFaceNormal(r, hitPoint.normalized());
        rec._mat = _mat;
        return true;
    }

    Aabb UnlimitedCone::boundingBox() const
    {
        Vec3 minPoint(_center.x(), _center.y(), _center.z());
        Vec3 maxPoint(_center.x(), _center.y(), _center.z());

        return Aabb(minPoint, maxPoint);
    }

    double UnlimitedCone::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return 0.0;
    }

    Vec3 UnlimitedCone::random(const Point3 &origin) const
    {
        return Vec3(1, 0, 0);
    }

    std::shared_ptr<Hittable> UnlimitedCone::applyTransformation(const Matrix &matrix)
    {
        switch (matrix.getType()) {
            case Matrix::Type::Translation: {
                _center = _center * matrix;
                break;
            }

            case Matrix::Type::RotationX:
            case Matrix::Type::RotationY:
            case Matrix::Type::RotationZ: {
                break;
            }

            case Matrix::Type::Scale: {
                break;
            }

            case Matrix::Type::ShearX:
            case Matrix::Type::ShearY:
            case Matrix::Type::ShearZ: {
                break;
            }
        }
        return createHittable<UnlimitedCone>(_center, _mat);
    }
}
