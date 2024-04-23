/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** BvhNode
*/

#ifndef BVHNODE_HPP_
    #define BVHNODE_HPP_
    #include "utils.hpp"
    #include "Aabb.hpp"
    #include "Hittable.hpp"
    #include "HittableList.hpp"
    #include <algorithm>

class BvhNode : public Hittable {
    public:
        BvhNode(HittableList list) : BvhNode(list.objects, 0, list.objects.size()) {

        }

        BvhNode(std::vector<std::shared_ptr<Hittable>> &objects, size_t start, size_t end) {
            bbox = Aabb::empty;
            for (size_t object_index=start; object_index < end; object_index++)
                bbox = Aabb(bbox, objects[object_index]->boundingBox());

            int axis = bbox.longestAxis();

            auto comparator = (axis == 0) ? boxXCompare
                            : (axis == 1) ? boxYCompare
                                        : boxZCompare;

            size_t object_span = end - start;

            if (object_span == 1) {
                left = right = objects[start];
            } else if (object_span == 2) {
                left = objects[start];
                right = objects[start+1];
            } else {
                std::sort(objects.begin() + start, objects.begin() + end, comparator);

                auto mid = start + object_span/2;
                left = std::make_shared<BvhNode>(objects, start, mid);
                right = std::make_shared<BvhNode>(objects, mid, end);
            }
        }

        bool hit(const Ray& r, Interval ray_t, HitRecord& rec) const override {
            if (!bbox.hit(r, ray_t))
                return false;

            bool hit_left = left->hit(r, ray_t, rec);
            bool hit_right = right->hit(r, Interval(ray_t.min, hit_left ? rec.t : ray_t.max), rec);

            return hit_left || hit_right;
        }

        Aabb boundingBox() const override { return bbox; }

    private:
        std::shared_ptr<Hittable> left;
        std::shared_ptr<Hittable> right;
        Aabb bbox;

        static bool boxCompare(
            const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b, int axis_index
        ) {
            auto a_axis_interval = a->boundingBox().axisInterval(axis_index);
            auto b_axis_interval = b->boundingBox().axisInterval(axis_index);
            return a_axis_interval.min < b_axis_interval.min;
        }

        static bool boxXCompare (const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b) {
            return boxCompare(a, b, 0);
        }

        static bool boxYCompare (const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b) {
            return boxCompare(a, b, 1);
        }

        static bool boxZCompare (const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b) {
            return boxCompare(a, b, 2);
        }
};

#endif /* !BVHNODE_HPP_ */
