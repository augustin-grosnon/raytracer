/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Dielectric.cpp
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

    bool Scene::registerDielectric(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        double intensity = 0;

        if (!primitive.exists("intensity")) {
            std::cerr << "RegisterMaterial: Dielectric: intensity variable not found" << std::endl;
            return true;
        }
        primitive.lookupValue("intensity", intensity);
        matName = mat + std::to_string(intensity);
        _materialMap[matName] = createMaterial<Dielectric>(intensity);
        return false;
    }
};
