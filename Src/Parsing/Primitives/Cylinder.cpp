/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Cylinder.cpp
*/

#include "Camera.hpp"
#include "Factory.hpp"
#include "Cylinder.hpp"
#include "Quad.hpp"
#include "Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"

namespace rtx
{
    void Scene::registerCylinder(const libconfig::Setting &cylinder)
    {
        Point3 origin;
        double radius = 0;
        double height = 0;
        std::string mat;
        std::string matName;

        if (!cylinder.exists("center") || !cylinder.exists("radius") || !cylinder.exists("height"))
            return;

        cylinder["center"].lookupValue("x", origin[0]);
        cylinder["center"].lookupValue("y", origin[1]);
        cylinder["center"].lookupValue("z", origin[2]);
        cylinder.lookupValue("radius", radius);
        cylinder.lookupValue("height", height);
        cylinder.lookupValue("material", mat);
        if (registerMaterial(cylinder, mat, matName))
            return;

        std::shared_ptr<Hittable> hittable =
                createHittable<Cylinder>(origin, radius, height, _materialMap[matName]);

        hittable = registerMatrices(cylinder, hittable);

        getWorldPart(origin.x(), origin.y(), origin.z()).add(hittable);
    }
};
