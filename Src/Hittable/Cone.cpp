/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Cone
*/

#include "Cone.hpp"
#include "HitRecord.hpp"

namespace rtx
{
    Cone::Cone(const Point3 &position, double radius,  double height, std::shared_ptr<Material> mat) :
    _position(position), _radius(radius), _height(height), _mat(mat)
    {}

    bool Cone::checkBot(const Ray &r, HitRecord &rec, double t) const {
    double bot = (_position.y() - r.origin().y()) / r.direction().y();
    Vec3 hitPoint_bot = r.origin() + r.direction() * bot;
    double dist_bot = (hitPoint_bot - _position).length(); // Distance entre le point d'intersection et le centre de la base
    if (bot > 0 && dist_bot <= _radius) {
        rec._t = t;
        rec._p = hitPoint_bot;
        Vec3 tmpOrigin = _position;
        Vec3 outward_normal = (tmpOrigin - Vec3(_position.x(), hitPoint_bot.y(), _position.z())).normalized(); // Normale orientée vers l'extérieur
        rec.setFaceNormal(r, outward_normal);
        rec._mat = _mat;
        return true;
    }
    return false;
}

bool Cone::hit(const Ray &r, Interval rayT, HitRecord &rec) const
{
    double a = Vec3::dot(r.direction(), r.direction()) - (1 + (_radius * _radius) / (_height * _height)) * (r.direction().z() * r.direction().z());
    Vec3 oc = r.direction() - _position;
    double b = 2.0 * (Vec3::dot(r.direction(), oc) - (1 + (_radius * _radius) / (_height * _height)) * (r.direction().z() * oc.z()));
    double c = Vec3::dot(oc, oc) - (1 + (_radius * _radius) / (_height * _height)) * (oc.z() * oc.z());

    double discriminant = pow(b, 2) - 4.0 * a * c;
    if (discriminant < 0) {
        return false;
    }

    double t = (-b - sqrt(discriminant)) / (2 * a);
    // if (!rayT.surrounds(t)) {
    //     t = (-b + sqrt(discriminant)) / (2 * a);
    //     if (!rayT.surrounds(t))
    //         return false;
    // }
    // if (t < 0)
    //     return false;

    Vec3 hitPoint = r.at(t);
    if (hitPoint.z() >= _position.z() && hitPoint.z() <= _position.z() + _height) {
        rec._t = t;
        rec._p = hitPoint;
        Vec3 outward_normal = (hitPoint - Vec3(_position.x(), hitPoint.y(), _position.z())).normalized();
        rec.setFaceNormal(r, outward_normal);
        rec._mat = _mat;
        return true;
    }
    return checkBot(r, rec, t);
}



    Aabb Cone::boundingBox() const
    {
        return _bbox;
    }

    double Cone::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        return 0.0;
    }

    Vec3 Cone::random(const Point3 &origin) const
    {
        return Vec3(1,0,0);
    }
}
