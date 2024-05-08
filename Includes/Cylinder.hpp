/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Cylinder
*/

#ifndef CYLINDER_HPP_
    #define CYLINDER_HPP_
    #include "Hittable.hpp"
    #include "HitRecord.hpp"

namespace rtx
{
    class Cylinder : public Hittable {
        public:
            Cylinder(const Point3 &origin, double radius, const Point3 &axis, std::shared_ptr<Material> mat);

            bool checkBotAndTop(const Ray &r, HitRecord &rec, double t) const;
            bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override;
            Aabb boundingBox() const override;
            double pdfValue(const Point3 &origin, const Vec3 &direction) const override;
            Vec3 random(const Point3 &origin) const override;

            std::shared_ptr<Hittable> applyTransformation(const Matrix &matrix) override { return nullptr; }

        protected:
        private:
            Point3 _origin;
            double _radius;
            Point3 _axis;
            double _height;
            std::shared_ptr<Material> _mat;
            Aabb _bbox;
            double _t;
    };
}

#endif /* !CYLINDER_HPP_ */
