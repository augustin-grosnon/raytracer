/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Sphere
*/

#ifndef SPHERE_HPP_
    #define SPHERE_HPP_
    #include "Hittable.hpp"
    #include "Onb.hpp"

namespace raytracer
{
    class Sphere : public Hittable {
        public:
            Sphere(const Point3 &center, double radius, std::shared_ptr<Material> mat)
                : center1(center), radius(fmax(0,radius)), mat(mat), isMoving(false)
            {
                auto rvec = Vec3(radius, radius, radius);
                bbox = Aabb(center1 - rvec, center1 + rvec);
            }

            Sphere(const Point3 &center1, const Point3 &center2, double radius, std::shared_ptr<Material> mat)
                : center1(center1), radius(fmax(0,radius)), mat(mat), isMoving(true)
            {
                auto rvec = Vec3(radius, radius, radius);
                Aabb box1(center1 - rvec, center1 + rvec);
                Aabb box2(center2 - rvec, center2 + rvec);
                bbox = Aabb(box1, box2);

                centerVec = center2 - center1;
            }

            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override
            {
                Point3 center = isMoving ? sphereCenter(r.time()) : center1;
                Vec3 oc = center - r.origin();
                auto a = r.direction().lengthSquared();
                auto h = dot(r.direction(), oc);
                auto c = oc.lengthSquared() - radius*radius;

                auto discriminant = h*h - a*c;
                if (discriminant < 0)
                    return false;

                auto sqrtd = sqrt(discriminant);

                auto root = (h - sqrtd) / a;
                if (!rayT.surrounds(root)) {
                    root = (h + sqrtd) / a;
                    if (!rayT.surrounds(root))
                        return false;
                }

                rec.t = root;
                rec.p = r.at(rec.t);
                Vec3 outwardNormal = (rec.p - center) / radius;
                rec.setFaceNormal(r, outwardNormal);
                getSphereUv(outwardNormal, rec.u, rec.v);
                rec.mat = mat;

                return true;
            }

            Aabb boundingBox() const override { return bbox; }

            double pdfValue(const Point3 &origin, const Vec3 &direction) const override {
                HitRecord rec;
                if (!this->hit(Ray(origin, direction), Interval(0.001, Math::infinity), rec))
                    return 0;

                auto cosThetaMax = sqrt(1 - radius*radius/(center1 - origin).lengthSquared());
                auto solidAngle = 2 * Math::pi * (1 - cosThetaMax);

                return  1 / solidAngle;
            }

            Vec3 random(const Point3 &origin) const override {
                Vec3 direction = center1 - origin;
                auto distanceSquared = direction.lengthSquared();
                Onb uvw;
                uvw.buildFromW(direction);
                return uvw.local(randomToSphere(radius, distanceSquared));
            }

        private:
            Point3 center1;
            double radius;
            std::shared_ptr<Material> mat;
            bool isMoving;
            Vec3 centerVec;
            Aabb bbox;

            Point3 sphereCenter(double time) const {
                return center1 + time*centerVec;
            }

            static void getSphereUv(const Point3 &p, double &u, double &v) {
                auto theta = acos(-p.y());
                auto phi = atan2(-p.z(), p.x()) + Math::pi;

                u = phi / (2*Math::pi);
                v = theta / Math::pi;
            }

            static Vec3 randomToSphere(double radius, double distanceSquared) {
                auto r1 = Math::randomDouble();
                auto r2 = Math::randomDouble();
                auto z = 1 + r2*(sqrt(1-radius*radius/distanceSquared) - 1);

                auto phi = 2*Math::pi*r1;
                auto x = cos(phi)*sqrt(1-z*z);
                auto y = sin(phi)*sqrt(1-z*z);

                return Vec3(x, y, z);
            }
    };
};

#endif /* !SPHERE_HPP_ */
