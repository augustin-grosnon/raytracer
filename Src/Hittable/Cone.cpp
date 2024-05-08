/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-rtracer-florent.guittre
** File description:
** Cone
*/

#include "Cone.hpp"
#include "HitRecord.hpp"
#include "Math/Matrix/Matrix.hpp"
#include "Factory.hpp"

namespace rtx
{
    Cone::Cone(const Point3 &center, double radius,  double height, std::shared_ptr<Material> mat) :
    _center(center), _radius(radius), _height(height), _mat(mat)
    {
        _center = Vec3(center.x(), center.y() + height, center.z());
        _base = center;
    }

    bool Cone::checkBot(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Vec3 oc = r.origin() - _base;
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
        if (hitPoint.y() >= _base.y() && hitPoint.y() <= _base.y() + _height)
            return false;
        if (r.direction().y() == 0)
            return false;

        double top = (_base.y() + _height - r.origin().y()) / r.direction().y();
        double bot = (_base.y() - r.origin().y()) / r.direction().y();

        if (top <= 0 || bot <= 0)
            return false;

        Vec3 hitPointTop = r.origin() + r.direction() * top;
        double distTop = Vec3::distance(hitPointTop, _base);

        Vec3 hitPointBot = r.origin() + r.direction() * bot;
        double distBot = Vec3::distance(hitPointBot, _base);

        if (distTop <= _radius) {
            Vec3 origin = r.origin();
            double dist1 = Vec3::distance(origin, hitPointTop);
            double dist2 = Vec3::distance(origin, hitPointBot);
            if (dist1 < dist2 || !((distBot < _radius) || distBot == _radius))
                return false;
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

    bool Cone::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Vec3 oc = r.origin() - _center;
        double k = pow((_radius / _height), 2);

        double a = pow(r.direction().x(), 2)  - k * pow(r.direction().y(), 2) + pow(r.direction().z(), 2);
        double b = 2 * (r.direction().x() * oc.x()  - k * r.direction().y() * oc.y() + r.direction().z() * oc.z());
        double c = pow(oc.x(), 2) - k * pow(oc.y(), 2) + pow(oc.z(), 2);
        double discriminant = pow(b, 2) - 4 * a * c;

        if (discriminant < 0)
            return checkBot(r, rayT, rec);;

        double t = (-b - sqrt(discriminant)) / (2.0 * a);
        if (!rayT.surrounds(t)) {
            t = (-b + sqrt(discriminant)) / (2.0 * a);
            if (!rayT.surrounds(t))
                return checkBot(r, rayT, rec);;
        }
        if (t < 0)
            return checkBot(r, rayT, rec);;
        double y = r.origin().y() + t * r.direction().y();
        if (y <= _center.y() && y >= _center.y() - _height) {
            Vec3 hitPoint = r.at(t);
            rec._t = t;
            rec._p = hitPoint;
            rec.setFaceNormal(r, hitPoint.normalized());
            rec._mat = _mat;
            return true;
        }
        return checkBot(r, rayT, rec);
    }

    Aabb Cone::boundingBox() const
    {
        Vec3 minPoint(_center.x() - _radius, _center.y() - _height, _center.z() - _radius);
        Vec3 maxPoint(_center.x() + _radius, _center.y(), _center.z() + _radius);

        return Aabb(minPoint, maxPoint);
    }

    double Cone::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return 0.0;
    }

    Vec3 Cone::random(const Point3 &origin) const
    {
        return Vec3(1, 0, 0);
    }

    std::shared_ptr<Hittable> Cone::applyTransformation(const Matrix &matrix)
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
                // std::clog << "(cone) matrix scale = " << std::endl << matrix << std::endl;
                // std::clog << "(cone) height scale = " << matrix._data[1][1] << std::endl;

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
        return createHittable<Cone>(_center, _radius, _height, _mat);
    }
}
