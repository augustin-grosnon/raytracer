/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** registerCamera.cpp
*/

#include "../../Includes/Camera.hpp"
#include "../../Includes/Factory.hpp"
#include "../../Includes/Sphere.hpp"
#include "../../Includes/Quad.hpp"
#include "../../Includes/Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "Metal.hpp"
#include "Isotropic.hpp"

namespace rtx
{
    void Scene::registerCamera(const libconfig::Setting &cameraLib)
    {
        double x = 0;
        double y = 0;
        double z = 0;

        for (const libconfig::Setting &element : cameraLib) {
            const std::string name(element.getName());
            // TODO: replace ifs by "switch cases with hashed string"
            if (name == "position") {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                _camera._lookfrom = Point3(x, y, z);
            }
            if (name == "observation_position") {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                _camera._lookat = Point3(x, y, z);
            }
            if (name == "rotation") {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                // TODO: fulfill camera rotation
            }
        }
        cameraLib.lookupValue("fieldOfView", _camera._vfov);
    }
};
