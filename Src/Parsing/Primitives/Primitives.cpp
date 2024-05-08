/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** registerPrimitives.cpp
*/

#include "Camera.hpp"
#include "Factory.hpp"
#include "Sphere.hpp"
#include "Quad.hpp"
#include "Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"

namespace rtx
{
    void Scene::registerPrimitives(const libconfig::Setting &primitives)
    {
        for (const libconfig::Setting &element : primitives) {
            const std::string name(element.getName());
            for (int i = 0; i < element.getLength(); i += 1) {
                if (name == "spheres")
                    registerSphere(element[i]);
                if (name == "quads")
                    registerQuad(element[i], Quad::Type::STANDARD);
                if (name == "boxes")
                    registerBox(element[i]);
                if (name == "cylinders")
                    registerCylinder(element[i]);
                if (name == "cones")
                    registerCone(element[i]);
                if (name == "lights")
                    registerQuad(element[i], Quad::Type::LIGHT);
            }
        }
    }
};
