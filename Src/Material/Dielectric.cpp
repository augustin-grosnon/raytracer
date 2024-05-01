/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Dielectric
*/

#include "Dielectric.hpp"

namespace rtx
{
    Dielectric::Dielectric(double refractionIndex)
        : refractionIndex(refractionIndex) {}

    bool Dielectric::scatter(const Ray &rIn, const HitRecord &rec, ScatterRecord &srec) const
    {
        srec.attenuation = Color(1.0, 1.0, 1.0);
        srec.pdfPtr = nullptr;
        srec.skipPdf = true;
        double ri = rec.frontFace ? (1.0/refractionIndex) : refractionIndex;

        Vec3 unitDirection = Vec3::unitVector(rIn.direction());
        double cosTheta = fmin(Vec3::dot(-unitDirection, rec.normal), 1.0);
        double sinTheta = sqrt(1.0 - cosTheta*cosTheta);

        bool cannotRefract = ri * sinTheta > 1.0;
        Vec3 direction;

        if (cannotRefract || reflectance(cosTheta, ri) > Math::randomDouble())
            direction = Vec3::reflect(unitDirection, rec.normal);
        else
            direction = Vec3::refract(unitDirection, rec.normal, ri);

        srec.skipPdfRay = Ray(rec.p, direction, rIn.time());
        return true;
    }

    double Dielectric::reflectance(double cosine, double refractionIndex)
    {
        auto r0 = (1 - refractionIndex) / (1 + refractionIndex);
        r0 = r0*r0;
        return r0 + (1-r0)*pow((1 - cosine),5);
    }
};
