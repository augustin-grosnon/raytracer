/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Quad
*/

#include "Quad.hpp"

namespace rtx
{
    Quad::Quad(const Point3 &Q, const Vec3 &u, const Vec3 &v, std::shared_ptr<Material> mat)
        : Q(Q), u(u), v(v), mat(mat)
    {
        auto n = Vec3::cross(u, v);
        normal = Vec3::unitVector(n);
        D = Vec3::dot(normal, Q);
        w = n / Vec3::dot(n, n);

        area = n.length();

        setBoundingBox();
    }

    void Quad::setBoundingBox()
    {
        auto bboxDiagonal1 = Aabb(Q, Q + u + v);
        auto bboxDiagonal2 = Aabb(Q + u, Q + v);
        bbox = Aabb(bboxDiagonal1, bboxDiagonal2);
    }

    bool Quad::isInterior(double a, double b, HitRecord &rec) const
    {
        Interval unitInterval = Interval(0, 1);

        if (!unitInterval.contains(a) || !unitInterval.contains(b))
            return false;

        rec.u = a;
        rec.v = b;
        return true;
    }

    Aabb Quad::boundingBox() const
    {
        return bbox;
    }

    bool Quad::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        auto denom = Vec3::dot(normal, r.direction());

        if (fabs(denom) < 1e-8)
            return false;

        auto t = (D - Vec3::dot(normal, r.origin())) / denom;
        if (!rayT.contains(t))
            return false;

        auto intersection = r.at(t);
        Vec3 planarHitptVector = intersection - Q;
        auto alpha = Vec3::dot(w, Vec3::cross(planarHitptVector, v));
        auto beta = Vec3::dot(w, Vec3::cross(u, planarHitptVector));

        if (!isInterior(alpha, beta, rec))
            return false;

        rec.t = t;
        rec.p = intersection;
        rec.mat = mat;
        rec.setFaceNormal(r, normal);

        return true;
    }

    double Quad::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        HitRecord rec;
        if (!this->hit(Ray(origin, direction), Interval(0.001, Math::infinity), rec))
            return 0;

        auto distance_squared = rec.t * rec.t * direction.lengthSquared();
        auto cosine = fabs(Vec3::dot(direction, rec.normal) / direction.length());

        return distance_squared / (cosine * area);
    }

    Vec3 Quad::random(const Point3 &origin) const
    {
        auto p = Q + (Math::randomDouble() * u) + (Math::randomDouble() * v);
        return p - origin;
    }

    std::shared_ptr<HittableList> Quad::box(const Point3 &a, const Point3 &b, std::shared_ptr<Material> mat)
    {
        auto sides = std::make_shared<HittableList>();

        auto min = Point3(fmin(a.x(), b.x()), fmin(a.y(), b.y()), fmin(a.z(), b.z()));
        auto max = Point3(fmax(a.x(), b.x()), fmax(a.y(), b.y()), fmax(a.z(), b.z()));

        auto dx = Vec3(max.x() - min.x(), 0, 0);
        auto dy = Vec3(0, max.y() - min.y(), 0);
        auto dz = Vec3(0, 0, max.z() - min.z());

        sides->add(std::make_shared<Quad>(Point3(min.x(), min.y(), max.z()),  dx,  dy, mat)); // front
        sides->add(std::make_shared<Quad>(Point3(max.x(), min.y(), max.z()), -dz,  dy, mat)); // right
        sides->add(std::make_shared<Quad>(Point3(max.x(), min.y(), min.z()), -dx,  dy, mat)); // back
        sides->add(std::make_shared<Quad>(Point3(min.x(), min.y(), min.z()),  dz,  dy, mat)); // left
        sides->add(std::make_shared<Quad>(Point3(min.x(), max.y(), max.z()),  dx, -dz, mat)); // top
        sides->add(std::make_shared<Quad>(Point3(min.x(), min.y(), min.z()),  dx,  dz, mat)); // bottom

        return sides;
    }
};
