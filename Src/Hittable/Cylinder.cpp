/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-rtracer-florent.guittre
** File description:
** Cylinder
*/

#include "Cylinder.hpp"

namespace rtx
{
    Cylinder::Cylinder(const Point3 &origin, double radius, const Point3 &axis, std::shared_ptr<Material> mat) :
    _origin(origin), _radius(radius), _axis(axis), _mat(mat)
    {
        _height = _axis.length();
    }

    bool Cylinder::checkBotAndTop(const Ray &r, HitRecord &rec, double t) const
    {
        double top = (_origin.y() + _height - r.origin().y()) / r.direction().y();
        double bot = (_origin.y() - r.origin().y()) / r.direction().y();
        if (top <= 0 || bot <= 0)
            return false;

        Vec3 hitPoint_top = r.origin() + r.direction() * top;
        double dist_top = sqrt((hitPoint_top.x() - _origin.x()) * (hitPoint_top.x() - _origin.x()) + (hitPoint_top.z() - _origin.z()) * (hitPoint_top.z() - _origin.z()));

        Vec3 hitPoint_bot = r.origin() + r.direction() * bot;
        double dist_bot = sqrt((hitPoint_bot.x() - _origin.x()) * (hitPoint_bot.x() - _origin.x()) + (hitPoint_bot.z() - _origin.z()) * (hitPoint_bot.z() - _origin.z()));

        if (dist_top <= _radius) {
            Vec3 origin = r.origin();
            double dist1 = Vec3::distance(origin, hitPoint_top);
            double dist2 = Vec3::distance(origin, hitPoint_bot);
            if (dist1 < dist2 || !((dist_bot < _radius) || dist_bot == _radius)) {
                rec._t = t;
                rec._p = hitPoint_top;
                rec.setFaceNormal(r, hitPoint_top.normalized());
                rec._mat = _mat;
                return true;
            }
        }

        if (dist_bot <= _radius) {
            rec._t = t;
            rec._p = hitPoint_bot;
            rec.setFaceNormal(r, hitPoint_bot.normalized());
            rec._mat = _mat;
            return true;
        }
        return false;
    }

    bool Cylinder::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Vec3 oc = r.origin() - _origin;
        double a = pow(r.direction().x(), 2) + pow(r.direction().z(), 2);
        double b = 2 * (oc.x() * r.direction().x() + oc.z() * r.direction().z());
        double c = pow(oc.x(), 2) + pow(oc.z(), 2) - pow(_radius, 2);

        double discriminant = pow(b, 2) - 4.0 * a * c;

        if (discriminant < 0) {
            return false;
        }
        double t = (-b - sqrt(discriminant)) / (2 * a);
        if (!rayT.surrounds(t)) {
            t = (-b + sqrt(discriminant)) / (2 * a);
            if (!rayT.surrounds(t))
                return false;
        }
        if (t < 0)
            return false;

        Vec3 hitPoint = r.at(t);
        if (hitPoint.y() >= _origin.y() && hitPoint.y() <= _origin.y() + _height) {
            rec._t = t;
            rec._p = hitPoint;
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
        return _bbox;
    }

    double Cylinder::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return 0.0;
    }

    Vec3 Cylinder::random(const Point3 &origin) const
    {
        return Vec3(1,0,0);
    }
}
