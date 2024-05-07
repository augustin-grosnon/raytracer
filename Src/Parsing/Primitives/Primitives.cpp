/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** registerPrimitives.cpp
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
    void Scene::registerPrimitives(const libconfig::Setting &primitives)
    {
        for (const libconfig::Setting &element : primitives) {
            const std::string name(element.getName());
            for (int i = 0; i < element.getLength(); i += 1) {
                if (name == "spheres")
                    registerSphere(element[i]);
                if (name == "quads")
                    registerQuad(element[i], Quad::Type::STANDARD);
                if (name == "lights")
                    registerQuad(element[i], Quad::Type::LIGHT);
            }
        }
    }
};
