/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** HittableList
*/

#ifndef HITTABLELIST_HPP_
    #define HITTABLELIST_HPP_
    #include "Math/Math.hpp"
    #include "Aabb.hpp"
    #include "Hittable.hpp"
    #include <vector>

namespace raytracer
{
    class HittableList : public Hittable {
        public:
            std::vector<std::shared_ptr<Hittable>> objects;

            HittableList() {};
            HittableList(std::shared_ptr<Hittable> object) {
                objects.push_back(object);
            }

            void clear() { objects.clear(); }

            void add(std::shared_ptr<Hittable> object) {
                objects.push_back(object);
                bbox = Aabb(bbox, object->boundingBox());
            }

            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override {
                HitRecord tempRec;
                bool hitAnything = false;
                auto closestSoFar = rayT.max;

                for (const auto &object : objects) {
                    if (object->hit(r, Interval(rayT.min, closestSoFar), tempRec)) {
                        hitAnything = true;
                        closestSoFar = tempRec.t;
                        rec = tempRec;
                    }
                }

                return hitAnything;
            }

            Aabb boundingBox() const override { return bbox; }

            double pdfValue(const Point3 &origin, const Vec3 &direction) const override {
                auto weight = 1.0 / objects.size();
                auto sum = 0.0;

                for (const auto &object : objects)
                    sum += weight * object->pdfValue(origin, direction);

                return sum;
            }

            Vec3 random(const Point3 &origin) const override {
                auto int_size = int(objects.size());
                return objects[Math::randomInt(0, int_size-1)]->random(origin);
            }

        private:
            Aabb bbox;
    };
};

#endif /* !HITTABLELIST_HPP_ */
