/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Lambertian
*/

#include "Lambertian.hpp"
#include "CosinePdf.hpp"
#include "SolidColor.hpp"
#include "Factory.hpp"

namespace rtx
{
    Lambertian:: Lambertian(const Color &albedo)
        : tex(createTexture<SolidColor>(albedo)) {}

    Lambertian::Lambertian(std::shared_ptr<Texture> tex)
        : tex(tex) {}

    bool Lambertian::scatter(const Ray &rIn, const HitRecord &rec, ScatterRecord &srec) const
    {
        srec.attenuation = tex->value(rec.u, rec.v, rec.p);
        srec.pdfPtr = createHittable<CosinePdf>(rec.normal);
        srec.skipPdf = false;
        return true;
    }

    double Lambertian::scatteringPdf(const Ray & rIn, const HitRecord &rec, const Ray &scattered) const
    {
        auto cosTheta = Vec3::dot(rec.normal, Vec3::unitVector(scattered.direction()));
        return cosTheta < 0 ? 0 : cosTheta / Math::pi;
    }
}
