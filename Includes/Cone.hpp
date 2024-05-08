/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Cone
*/

#ifndef CONE_HPP_
    #define CONE_HPP_
    #include "Hittable.hpp"

namespace rtx
{
    class Cone : public Hittable {
        public:
            Cone(const Point3 &center, double radius, double height, std::shared_ptr<Material> mat);

            bool checkBot(const Ray &r, Interval rayT, HitRecord &rec) const;
            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override;
            Aabb boundingBox() const override;
            double pdfValue(const Point3 &origin, const Vec3 &direction) const override;
            Vec3 random(const Point3 &origin) const override;

            std::shared_ptr<Hittable> applyTransformation(const Matrix &matrix) override { return nullptr; }
        protected:
        private:
            Point3 _center;
            Point3 _base;
            double _radius;
            double _height;
            std::shared_ptr<Material> _mat;
            Aabb _bbox;
    };
}

#endif /* !CONE_HPP_ */
