/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Sphere.cpp
*/

#include "../../../Includes/Camera.hpp"
#include "../../../Includes/Factory.hpp"
#include "../../../Includes/Sphere.hpp"
#include "../../../Includes/Quad.hpp"
#include "../../../Includes/Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"

namespace rtx
{
    void Scene::registerSphere(const libconfig::Setting &sphere)
    {
        double x = 0;
        double y = 0;
        double z = 0;
        double radius = 0;
        std::string mat;
        std::string matName;

        if (!sphere.exists("x") || !sphere.exists("y") || !sphere.exists("z")
            || !sphere.exists("r") || !sphere.exists("material"))
            return;

        sphere.lookupValue("x", x);
        sphere.lookupValue("y", y);
        sphere.lookupValue("z", z);
        sphere.lookupValue("r", radius);
        sphere.lookupValue("material", mat);
        if (registerMaterial(sphere, mat, matName))
            return;

        std::shared_ptr<Hittable> hittable =
                createHittable<Sphere>(Point3(x, y, z), radius, _materialMap[matName]);

        hittable = std::move(registerMatrices(sphere, hittable));

        getWorldPart(x, y, z).add(hittable);
    };
};
