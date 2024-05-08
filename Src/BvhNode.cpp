/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** BvhNode
*/

#include "BvhNode.hpp"
#include "Factory.hpp"

namespace rtx
{
    BvhNode::BvhNode(HittableList list)
    : BvhNode(list.objects, 0, list.objects.size())
    {
    }

    BvhNode::BvhNode(std::vector<std::shared_ptr<Hittable>> &objects, size_t start, size_t end)
    {
        bbox = Aabb::empty;
        for (size_t objectIndex = start; objectIndex < end; objectIndex++)
            bbox = Aabb(bbox, objects[objectIndex]->boundingBox());

        int axis = bbox.longestAxis();

        auto comparator = (axis == 0) ? boxXCompare
                        : (axis == 1) ? boxYCompare
                                    : boxZCompare;

        size_t objectSpan = end - start;

        if (objectSpan == 1) {
            left = right = objects[start];
        } else if (objectSpan == 2) {
            left = objects[start];
            right = objects[start+1];
        } else {
            std::sort(objects.begin() + start, objects.begin() + end, comparator);

            auto mid = start + objectSpan/2;
            left = createHittable<BvhNode>(objects, start, mid);
            right = createHittable<BvhNode>(objects, mid, end);
        }
    }

    bool BvhNode::hit(const Ray& r, Interval ray_t, HitRecord& rec) const
    {
        if (!bbox.hit(r, ray_t))
            return false;

        bool hit_left = left->hit(r, ray_t, rec);
        bool hit_right = right->hit(r, Interval(ray_t.min, hit_left ? rec.t : ray_t.max), rec);

        return hit_left || hit_right;
    }

    Aabb BvhNode::boundingBox() const
    {
        return bbox;
    }

    double BvhNode::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        if (!bbox.hit(Ray(origin, direction), Interval(0, Math::infinity)))
            return 0.0;

        double pdfLeft = left->pdfValue(origin, direction);
        double pdfRight = right->pdfValue(origin, direction);

        double pdfTotal = pdfLeft + pdfRight;
        return pdfTotal * 0.5;
    }

    Vec3 BvhNode::random(const Point3 &origin) const
    {
        if (!bbox.hit(Ray(origin, Vec3(1, 0, 0)), Interval(0, Math::infinity)))
            return Vec3(0, 1, 0);

        if (Math::randomDouble() < 0.5) {
            return left->random(origin);
        } else {
            return right->random(origin);
        }
    }

    bool BvhNode::boxCompare(const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b, int axis_index)
    {
        auto a_axis_interval = a->boundingBox().axisInterval(axis_index);
        auto b_axis_interval = b->boundingBox().axisInterval(axis_index);
        return a_axis_interval.min < b_axis_interval.min;
    }

    bool BvhNode::boxXCompare(const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b)
    {
        return boxCompare(a, b, 0);
    }

    bool BvhNode::boxYCompare(const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b)
    {
        return boxCompare(a, b, 1);
    }

    bool BvhNode::boxZCompare(const std::shared_ptr<Hittable> a, const std::shared_ptr<Hittable> b)
    {
        return boxCompare(a, b, 2);
    }
};
