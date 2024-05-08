/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Materials.cpp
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

    bool Scene::registerMaterial(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        if (_materialMap.find(mat) != _materialMap.end())
            return false;
        if (mat == "Dielectric")
            return registerDielectric(primitive, mat, matName);
        if (mat == "Lambertian" || "DiffuseLight" || "Metal" || "Isotropic")
            return colorBasedMaterial(primitive, mat, matName);
        if (mat == "m") {
            _materialMap[mat] = createMaterial<Material>();
            return false;
        }
        std::cerr << "Scene: Failed to create material \"" << mat << "\" (name not known)" << std::endl;
        return true;
    }
};
