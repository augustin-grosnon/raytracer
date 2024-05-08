/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Box.cpp
*/

#include "Camera.hpp"
#include "Factory.hpp"
#include "Box.hpp"
#include "Quad.hpp"
#include "Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"

namespace rtx
{
    void Scene::registerBox(const libconfig::Setting &box)
    {
        Vec3 posUpLeft;
        Vec3 posDownRight;
        std::string mat;
        std::string matName;

        if (!box.exists("positionUpLeft") || !box.exists("positionDownRight"))
            return;

        box["positionUpLeft"].lookupValue("x", posUpLeft[0]);
        box["positionUpLeft"].lookupValue("y", posUpLeft[1]);
        box["positionUpLeft"].lookupValue("z", posUpLeft[2]);
        box["positionDownRight"].lookupValue("x", posDownRight[0]);
        box["positionDownRight"].lookupValue("y", posDownRight[1]);
        box["positionDownRight"].lookupValue("z", posDownRight[2]);
        box.lookupValue("material", mat);
        if (registerMaterial(box, mat, matName))
            return;

        std::shared_ptr<Hittable> hittable =
                createHittable<Box>(posUpLeft, posDownRight, _materialMap[matName]);

        hittable = registerMatrices(box, hittable);

        getWorldPart(posUpLeft.x(), posUpLeft.y(), posUpLeft.z()).add(hittable);
    }
};
