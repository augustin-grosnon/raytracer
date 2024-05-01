/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Metal
*/

#include "Metal.hpp"

namespace rtx
{
    Metal::Metal(const Color &albedo, double fuzz)
        : albedo(albedo), fuzz(fuzz < 1 ? fuzz : 1) {}

    bool Metal::scatter(const Ray &rIn, const HitRecord &rec, ScatterRecord &srec) const
    {
        Vec3 reflected = Vec3::reflect(rIn.direction(), rec.normal);
        reflected = Vec3::unitVector(reflected) + (fuzz * Vec3::randomUnitVector());

        srec.attenuation = albedo;
        srec.pdfPtr = nullptr;
        srec.skipPdf = true;
        srec.skipPdfRay = Ray(rec.p, reflected, rIn.time());

        return true;
    }
};
