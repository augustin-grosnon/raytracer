/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** SceneSpecificValueRegister.cpp
*/

#include "../Includes/Camera.hpp"
#include "../Includes/Factory.hpp"
#include "../Includes/Sphere.hpp"
#include "../Includes/Scene.hpp"

void Scene::registerCamera(const libconfig::Setting &cameraLib)
{
    double x, y, z = 0;

    for (const libconfig::Setting &element : cameraLib) {
        const std::string name(element.getName());

        // TODO: replace ifs by "switch cases with hashed string"
        if (name == "position") {
            element.lookupValue("x", x);
            element.lookupValue("y", y);
            element.lookupValue("z", z);
            //camera.lookfrom = Point3(x, y, z);
        }
        if (name == "rotation") {
            element.lookupValue("x", x);
            element.lookupValue("y", y);
            element.lookupValue("z", z);
            // TODO: fulfill camera rotation
        }
        if (name == "fieldOfView") {
            //cameraLib.lookupValue(name.c_str(), camera.vfov);
        }
    }
}

void Scene::registerSphere(const libconfig::Setting &sphere)
{
    double x, y, z = 0;
    double radius = 0;

    sphere.lookupValue("x", x);
    sphere.lookupValue("y", y);
    sphere.lookupValue("z", z);
    sphere.lookupValue("r", radius);
    std::clog << "Sphere -- " << Point3(x, y, z) << " ; " << radius << std::endl;
    world.add(createHittable<Sphere>(Point3(x, y, z), radius, glass)); // TODO: how to set material?
}

void Scene::registerPrimitives(const libconfig::Setting &primitives)
{
    for (const libconfig::Setting &element : primitives) {
        const std::string name(element.getName());
        if (name == "spheres")
            for (int i = 0; i < element.getLength(); i += 1)
                registerSphere(element[i]);
        //if (name == "planes") {
        //    for (const libconfig::Setting &primitive : element[0]) {
        //        std::cout << "primitive -- " << element.getName() << " (" << types[element.getType()] << ")" << std::endl;
        //    }
        //}
    }
}
