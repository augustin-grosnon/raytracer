/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Sphere
*/

#include "Sphere.hpp"
#include "HitRecord.hpp"
#include "../../Includes/Math/Matrix/Matrix.hpp"

namespace rtx
{
    Sphere::Sphere(
        const Point3 &center,
        double radius,
        std::shared_ptr<Material> mat,
        std::shared_ptr<Texture> normalMap
    )
        : center1(center),
        radius(fmax(0,radius)),
        mat(mat),
        isMoving(false),
        normalMap(normalMap)
    {
        auto rvec = Vec3(radius, radius, radius);
        bbox = Aabb(center1 - rvec, center1 + rvec);
    }

    Sphere::Sphere(const Point3 &center1, const Point3 &center2, double radius, std::shared_ptr<Material> mat)
        : center1(center1), radius(fmax(0,radius)), mat(mat), isMoving(true)
    {
        auto rvec = Vec3(radius, radius, radius);
        Aabb box1(center1 - rvec, center1 + rvec);
        Aabb box2(center2 - rvec, center2 + rvec);
        bbox = Aabb(box1, box2);

        centerVec = center2 - center1;
    }

    bool Sphere::hit(const Ray &r, Interval rayT, HitRecord &rec) const
    {
        Point3 center = isMoving ? sphereCenter(r.time()) : center1;
        Vec3 oc = center - r.origin();
        auto a = r.direction().lengthSquared();
        auto h = Vec3::dot(r.direction(), oc);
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

        if (normalMap) {
            rec.normal = getNormalFromMap(rec.p);
        } else {
            rec.normal = (rec.p - center) / radius;
        }

        rec.mat = mat;
        rec.setFaceNormal(r, rec.normal);

        return true;
    }

    Vec3 Sphere::getNormalFromMap(const Point3 &p) const
    {
        Color normalMapColor = normalMap->value(0, 0, p);
        Vec3 normalMapVec = Vec3(normalMapColor.r(), normalMapColor.g(), normalMapColor.b());
        Vec3 perturbedNormal = 2 * normalMapVec - Vec3(1, 1, 1);
        return perturbedNormal;
    }

    Aabb Sphere::boundingBox() const
    {
        return bbox;
    }

    double Sphere::pdfValue(const Point3 &origin, const Vec3 &direction) const
    {
        HitRecord rec;
        if (!this->hit(Ray(origin, direction), Interval(0.001, Math::infinity), rec))
            return 0;

        auto cosThetaMax = sqrt(1 - radius*radius/(center1 - origin).lengthSquared());
        auto solidAngle = 2 * Math::pi * (1 - cosThetaMax);

        return  1 / solidAngle;
    }

    Vec3 Sphere::random(const Point3 &origin) const
    {
        Vec3 direction = center1 - origin;
        auto distanceSquared = direction.lengthSquared();
        Onb uvw;
        uvw.buildFromW(direction);
        return uvw.local(randomToSphere(radius, distanceSquared));
    }

    Point3 Sphere::sphereCenter(double time) const
    {
        return center1 + time*centerVec;
    }

    void Sphere::getSphereUv(const Point3 &p, double &u, double &v)
    {
        auto theta = acos(-p.y());
        auto phi = atan2(-p.z(), p.x()) + Math::pi;

        u = phi / (2*Math::pi);
        v = theta / Math::pi;
    }

    Vec3 Sphere::randomToSphere(double radius, double distanceSquared)
    {
        auto r1 = Math::randomDouble();
        auto r2 = Math::randomDouble();
        auto z = 1 + r2*(sqrt(1-radius*radius/distanceSquared) - 1);

        auto phi = 2*Math::pi*r1;
        auto x = cos(phi)*sqrt(1-z*z);
        auto y = sin(phi)*sqrt(1-z*z);

        return Vec3(x, y, z);
    }

    std::shared_ptr<Hittable> Sphere::applyTransformation(const Matrix &matrix)
    {
        center1 = center1 * matrix;

        switch (matrix.getType()) {
            case Matrix::Type::Translation: {
                //spherePtr->center1 = center1 * matrix;
                Vec3 offset(matrix.data[3][0], matrix.data[3][1], matrix.data[3][2]);
                bbox = bbox + offset;
                break;
            }

            case Matrix::Type::RotationX:
            case Matrix::Type::RotationY:
            case Matrix::Type::RotationZ: {

                break;
            }

            case Matrix::Type::ScaleRadius: {
                radius *= matrix.data[0][0];
                center1 /= matrix.data[0][0];
                break;
            }

            case Matrix::Type::ShearX:
            case Matrix::Type::ShearY:
            case Matrix::Type::ShearZ: {
                center1 = center1 * matrix;
                break;
            }
        }
        return make_shared<Sphere>(center1, radius, mat);
    }
};
