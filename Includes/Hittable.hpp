/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Hittable
*/

#ifndef HITTABLE_HPP_
    #define HITTABLE_HPP_
    #include "Math/Math.hpp"
    #include "Aabb.hpp"

namespace raytracer
{
    class Material;

    class HitRecord {
        public:
            Point3 p;
            Vec3 normal;
            std::shared_ptr<Material> mat;
            double t;
            double u;
            double v;
            bool frontFace;

            void setFaceNormal(const Ray &r, const Vec3 &outwardNormal) {
                frontFace = dot(r.direction(), outwardNormal) < 0;
                normal = frontFace ? outwardNormal : -outwardNormal;
            }
    };

    class Hittable {
        public:
            virtual ~Hittable() = default;

            virtual bool hit(const Ray &r, Interval rayT, HitRecord &rec) const = 0;

            virtual Aabb boundingBox() const = 0;

            // virtual double pdfValue(const Point3 &origin, const Vec3 &direction) const {
            //     return 0.0;
            // }

            // virtual Vec3 random(const Point3 &origin) const {
            //     return Vec3(1,0,0);
            // }

            virtual double pdfValue(const Point3 &origin, const Vec3 &direction) const = 0;

            virtual Vec3 random(const Point3 &origin) const = 0;
    };

    class Translate : public Hittable {
        public:
            Translate(std::shared_ptr<Hittable> object, const Vec3 &offset)
                : object(object), offset(offset)
            {
                bbox = object->boundingBox() + offset;
            }

            bool hit(const Ray &r, Interval ray_t, HitRecord &rec) const override {
                Ray offsetR(r.origin() - offset, r.direction(), r.time());

                if (!object->hit(offsetR, ray_t, rec))
                    return false;

                rec.p += offset;

                return true;
            }

            Aabb boundingBox() const override { return bbox; }

            double pdfValue(const Point3 &origin, const Vec3 &direction) const override
            {
                return object->pdfValue(origin - offset, direction);
            }

            Vec3 random(const Point3 &origin) const override
            {
                return object->random(origin - offset);
            }

        private:
            std::shared_ptr<Hittable> object;
            Vec3 offset;
            Aabb bbox;
    };

    class RotateY : public Hittable {
        public:
            RotateY(std::shared_ptr<Hittable> object, double angle) : object(object) {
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

            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override {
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

            Aabb boundingBox() const override { return bbox; }

            double pdfValue(const Point3 &origin, const Vec3 &direction) const override
            {
                return object->pdfValue(rotate(origin), rotate(direction));
            }

            Vec3 random(const Point3 &origin) const override
            {
                return object->random(rotate(origin));
            }

        private:
            std::shared_ptr<Hittable> object;
            double sinTheta;
            double cosTheta;
            Aabb bbox;

            Point3 rotate(const Point3 &p) const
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
};

#endif /* !HITTABLE_HPP_ */
