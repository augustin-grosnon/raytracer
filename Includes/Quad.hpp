/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Quad
*/

#ifndef QUAD_HPP_
    #define QUAD_HPP_
    #include "Math/Math.hpp"
    #include "Hittable.hpp"
    #include "HittableList.hpp"

namespace raytracer
{
    class Quad : public Hittable {
        public:
            enum class Type {
                STANDARD,
                LIGHT
            };

            Quad(const Point3 &Q, const Vec3 &u, const Vec3 &v, std::shared_ptr<Material> mat)
                : Q(Q), u(u), v(v), mat(mat)
            {
                auto n = cross(u, v);
                normal = unitVector(n);
                D = dot(normal, Q);
                w = n / dot(n, n);

                area = n.length();

                setBoundingBox();
            }

            virtual void setBoundingBox() {
                auto bboxDiagonal1 = Aabb(Q, Q + u + v);
                auto bboxDiagonal2 = Aabb(Q + u, Q + v);
                bbox = Aabb(bboxDiagonal1, bboxDiagonal2);
            }

            Aabb boundingBox() const override { return bbox; }

            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override {
                auto denom = dot(normal, r.direction());

                if (fabs(denom) < 1e-8)
                    return false;

                auto t = (D - dot(normal, r.origin())) / denom;
                if (!rayT.contains(t))
                    return false;

                auto intersection = r.at(t);
                Vec3 planarHitptVector = intersection - Q;
                auto alpha = dot(w, cross(planarHitptVector, v));
                auto beta = dot(w, cross(u, planarHitptVector));

                if (!isInterior(alpha, beta, rec))
                    return false;

                rec.t = t;
                rec.p = intersection;
                rec.mat = mat;
                rec.setFaceNormal(r, normal);

                return true;
            }

            virtual bool isInterior(double a, double b, HitRecord &rec) const {
                Interval unitInterval = Interval(0, 1);

                if (!unitInterval.contains(a) || !unitInterval.contains(b))
                    return false;

                rec.u = a;
                rec.v = b;
                return true;
            }

            double pdfValue(const Point3 &origin, const Vec3 &direction) const override {
                HitRecord rec;
                if (!this->hit(Ray(origin, direction), Interval(0.001, Math::infinity), rec))
                    return 0;

                auto distance_squared = rec.t * rec.t * direction.lengthSquared();
                auto cosine = fabs(dot(direction, rec.normal) / direction.length());

                return distance_squared / (cosine * area);
            }

            Vec3 random(const Point3 &origin) const override {
                auto p = Q + (Math::randomDouble() * u) + (Math::randomDouble() * v);
                return p - origin;
            }

        private:
            Point3 Q;
            Vec3 u;
            Vec3 v;
            Vec3 w;
            std::shared_ptr<Material> mat;
            Aabb bbox;
            Vec3 normal;
            double D;
            double area;
    };

    static std::shared_ptr<HittableList> box(const Point3 &a, const Point3 &b, std::shared_ptr<Material> mat)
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

#endif /* !QUAD_HPP_ */
