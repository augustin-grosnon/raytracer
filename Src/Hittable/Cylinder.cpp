/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-rtracer-florent.guittre
** File description:
** Cylinder
*/

#include "Cylinder.hpp"
#include "Math/Matrix/Matrix.hpp"
#include "Factory.hpp"

namespace rtx
{
    Cylinder::Cylinder(const Point3 &center, double radius, double height, std::shared_ptr<Material> mat) :
    _center(center), _radius(radius), _height(height), _mat(mat)
    {
    }

    bool Cylinder::checkBotAndTop(const Ray &r, HitRecord &rec, double t) const
    {
        double top = (_center.y() + _height - r.origin().y()) / r.direction().y();
        double bot = (_center.y() - r.origin().y()) / r.direction().y();
        if (top <= 0 || bot <= 0)
            return false;

        Vec3 hitPointTop = r.origin() + r.direction() * top;
        double distTop = Vec3::distance(hitPointTop, _center);

        Vec3 hitPointBot = r.origin() + r.direction() * bot;
        double distBot = Vec3::distance(hitPointBot, _center);

        if (distTop <= _radius) {
            Vec3 origin = r.origin();
            double dist1 = Vec3::distance(origin, hitPointTop);
            double dist2 = Vec3::distance(origin, hitPointBot);
            if (dist1 < dist2 || distBot >= _radius) {
                rec._t = t;
                rec._p = hitPointTop;
                rec.setFaceNormal(r, hitPointTop.normalized());
                rec._mat = _mat;
                return true;
            }
        }

        if (distBot <= _radius) {
            rec._t = t;
            rec._p = hitPointBot;
            rec.setFaceNormal(r, hitPointBot.normalized());
            rec._mat = _mat;
            return true;
        }
        return false;
    }

    bool Cylinder::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Vec3 oc = r.origin() - _center;
        double a = pow(r.direction().x(), 2) + pow(r.direction().z(), 2);
        double b = 2 * (oc.x() * r.direction().x() + oc.z() * r.direction().z());
        double c = pow(oc.x(), 2) + pow(oc.z(), 2) - pow(_radius, 2);

        double discriminant = pow(b, 2) - 4.0 * a * c;

        if (discriminant < 0)
            return false;
        double t = (-b - sqrt(discriminant)) / (2 * a);
        if (!rayT.surrounds(t)) {
            t = (-b + sqrt(discriminant)) / (2 * a);
            if (!rayT.surrounds(t))
                return false;
        }
        if (t < 0)
            return false;

        Vec3 hitPoint = r.at(t);
        if (hitPoint.y() >= _center.y() && hitPoint.y() <= _center.y() + _height) {
            rec._t = t;
            rec._p = r.at(t);
            rec.setFaceNormal(r, hitPoint.normalized());
            rec._mat = _mat;
            return true;
        }
        if (r.direction().y() == 0)
            return false;
        return checkBotAndTop(r, rec, t);
    }

    Aabb Cylinder::boundingBox() const
    {
        Vec3 minPoint(_center.x() - _radius, _center.y(), _center.z() - _radius);
        Vec3 maxPoint(_center.x() + _radius, _center.y() + _height, _center.z() + _radius);

        return Aabb(minPoint, maxPoint);
    }

    double Cylinder::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return 0.0;
    }

    Vec3 Cylinder::random(const Point3 &origin) const
    {
        return Vec3(1,0,0);
    }

    std::shared_ptr<Hittable> Cylinder::applyTransformation(const Matrix &matrix)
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
                // std::clog << "(cylinder) matrix scale = " << std::endl << matrix << std::endl;
                // std::clog << "(cylinder) height scale = " << matrix._data[1][1] << std::endl;

                _radius *= matrix._data[0][0];
                _height *= matrix._data[1][1];
                break;
            }

            case Matrix::Type::ShearX:
            case Matrix::Type::ShearY:
            case Matrix::Type::ShearZ: {
                break;
            }
        }
        return createHittable<Cylinder>(_center, _radius, _height, _mat);
    }
}
