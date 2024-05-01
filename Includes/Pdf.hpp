/*
** EPITECH PROJECT, 2024
** raytracerPreparations++
** File description:
** Pdf
*/

#ifndef PDF_HPP_
    #define PDF_HPP_
    #include "Math/Math.hpp"
    #include "HittableList.hpp"
    #include "Onb.hpp"

namespace raytracer
{
    class Pdf {
        public:
            virtual ~Pdf() {}

            virtual double value(const Vec3 &direction) const = 0;
            virtual Vec3 generate() const = 0;
    };

    class CosinePdf : public Pdf {
        public:
            CosinePdf(const Vec3 &w) { uvw.buildFromW(w); }

            double value(const Vec3 &direction) const override {
                auto cosine_theta = dot(unitVector(direction), uvw.w());
                return fmax(0, cosine_theta/Math::pi);
            }

            Vec3 generate() const override {
                return uvw.local(randomCosineDirection());
            }

        private:
            Onb uvw;
    };

    class SpherePdf : public Pdf {
        public:
            SpherePdf() { }

            double value(const Vec3 &direction) const override {
                return 1/ (4 * Math::pi);
            }

            Vec3 generate() const override {
                return randomUnitVector();
            }
    };

    class HittablePdf : public Pdf {
        public:
            HittablePdf(const Hittable &objects, const Point3 &origin)
            : objects(objects), origin(origin)
            {}

            double value(const Vec3 &direction) const override {
                return objects.pdfValue(origin, direction);
            }

            Vec3 generate() const override {
                return objects.random(origin);
            }

        private:
            const Hittable &objects;
            Point3 origin;
    };


    class MixturePdf : public Pdf {
        public:
            MixturePdf(std::shared_ptr<Pdf> p0, std::shared_ptr<Pdf> p1) {
                p[0] = p0;
                p[1] = p1;
            }

            double value(const Vec3 &direction) const override {
                return 0.5 * p[0]->value(direction) + 0.5 *p[1]->value(direction);
            }

            Vec3 generate() const override {
                if (Math::randomDouble() < 0.5)
                    return p[0]->generate();
                else
                    return p[1]->generate();
            }

        private:
            std::shared_ptr<Pdf> p[2];
    };
};

#endif /* !PDF_HPP_ */
