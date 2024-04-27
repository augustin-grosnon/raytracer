/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** ConstantMedium
*/

#ifndef CONSTANTMEDIUM_HPP_
    #define CONSTANTMEDIUM_HPP_
    #include "Math.hpp"
    #include "Hittable.hpp"
    #include "Material.hpp"
    #include "Texture.hpp"

class ConstantMedium : public Hittable {
    public:
        ConstantMedium(std::shared_ptr<Hittable> boundary, double density, std::shared_ptr<Texture> tex)
        : boundary(boundary), negInvDensity(-1/density),
            phaseFunction(std::make_shared<Isotropic>(tex))
        {}

        ConstantMedium(std::shared_ptr<Hittable> boundary, double density, const Color &albedo)
        : boundary(boundary), negInvDensity(-1/density),
            phaseFunction(std::make_shared<Isotropic>(albedo))
        {}

        bool hit(const Ray &r, Interval rayT, HitRecord &rec) const override {
            const bool enableDebug = false;
            const bool debugging = enableDebug && Math::randomDouble() < 0.00001;

            HitRecord rec1;
            HitRecord rec2;

            if (!boundary->hit(r, Interval::universe, rec1))
                return false;

            if (!boundary->hit(r, Interval(rec1.t+0.0001, Math::infinity), rec2))
                return false;

            if (debugging) std::clog << "\ntMin=" << rec1.t << ", tMax=" << rec2.t << '\n';

            if (rec1.t < rayT.min) rec1.t = rayT.min;
            if (rec2.t > rayT.max) rec2.t = rayT.max;

            if (rec1.t >= rec2.t)
                return false;

            if (rec1.t < 0)
                rec1.t = 0;

            auto rayLength = r.direction().length();
            auto distanceInsideBoundary = (rec2.t - rec1.t) * rayLength;
            auto hitDistance = negInvDensity * log(Math::randomDouble());

            if (hitDistance > distanceInsideBoundary)
                return false;

            rec.t = rec1.t + hitDistance / rayLength;
            rec.p = r.at(rec.t);

            if (debugging) {
                std::clog << "hitDistance = " <<  hitDistance << '\n'
                        << "rec.t = " <<  rec.t << '\n'
                        << "rec.p = " <<  rec.p << '\n';
            }

            rec.normal = Vec3(1,0,0);
            rec.frontFace = true;
            rec.mat = phaseFunction;

            return true;
        }

        Aabb boundingBox() const override { return boundary->boundingBox(); }

    private:
        std::shared_ptr<Hittable> boundary;
        double negInvDensity;
        std::shared_ptr<Material> phaseFunction;
};

#endif /* !CONSTANTMEDIUM_HPP_ */
