/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Triangle.cpp
*/

#include "Camera.hpp"
#include "Factory.hpp"
#include "Sphere.hpp"
#include "Triangle.hpp"
#include "Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"
#include "ImageTexture.hpp"

namespace rtx
{
    void Scene::registerTriangle(const libconfig::Setting &triangle)
    {
        Vec3 a;
        Vec3 b;
        Vec3 c;
        std::string mat;
        std::string matName;

        for (auto &element : triangle) {
            const std::string name(element.getName());
            if (name == "a" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", a[0]);
                element.lookupValue("y", a[1]);
                element.lookupValue("z", a[2]);
            }
            if (name == "b" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", b[0]);
                element.lookupValue("y", b[1]);
                element.lookupValue("z", b[2]);
            }
            if (name == "c" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", c[0]);
                element.lookupValue("y", c[1]);
                element.lookupValue("z", c[2]);
            }
        }
        triangle.lookupValue("material", mat);
        if (registerMaterial(triangle, mat, matName))
            return;
        std::shared_ptr<Hittable> hittablePtr = createHittable<Triangle>(a, b, c, _materialMap[matName]);

        hittablePtr = registerMatrices(triangle, hittablePtr);

        // TODO: how to do with clustering?
    }
};
