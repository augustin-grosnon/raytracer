/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Cone.cpp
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
#include "Cone.hpp"

namespace rtx
{
    void Scene::registerCone(const libconfig::Setting &cone)
    {
        Point3 origin;
        double radius = 0;
        double height = 0;
        std::string mat;
        std::string matName;

        if (!cone.exists("center") || !cone.exists("radius") || !cone.exists("height"))
            return;

        cone["center"].lookupValue("x", origin[0]);
        cone["center"].lookupValue("y", origin[1]);
        cone["center"].lookupValue("z", origin[2]);
        cone.lookupValue("radius", radius);
        cone.lookupValue("height", height);
        cone.lookupValue("material", mat);
        if (registerMaterial(cone, mat, matName))
            return;

        std::shared_ptr<Hittable> hittable =
                createHittable<Cone>(origin, radius, height, _materialMap[matName]);

        hittable = registerMatrices(cone, hittable);

        getWorldPart(origin.x(), origin.y(), origin.z()).add(hittable);
    }
};
