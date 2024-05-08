/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Isotropic
*/

#include "Isotropic.hpp"
#include "SpherePdf.hpp"
#include "SolidColor.hpp"
#include "Factory.hpp"

namespace rtx
{
    Isotropic::Isotropic(const Color &albedo)
        : tex(createTexture<SolidColor>(albedo)) {}

    Isotropic::Isotropic(std::shared_ptr<Texture> tex)
        : tex(tex) {}

    bool Isotropic::scatter(const Ray &rIn, const HitRecord &rec, ScatterRecord &srec) const
    {
        srec.attenuation = tex->value(rec.u, rec.v, rec.p);
        srec.pdfPtr = createHittable<SpherePdf>(); // TODO: replace SpherePdf to work with other shapes
        srec.skipPdf = false;
        return true;
    }

    double Isotropic::scatteringPdf(const Ray &rIn, const HitRecord& rec, const Ray &scattered) const
    {
        return 1 / (4 * Math::pi);
    }
};
