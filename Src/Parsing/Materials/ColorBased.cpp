/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** colorBased.cpp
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
    bool Scene::colorBasedMaterial(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        Color colorVec;
        double fuzz;

        if (!primitive.exists("color")) {
            std::cerr << "RegisterMaterial: " << mat << ": color variable not found" << std::endl;
            return true;
        }
        const libconfig::Setting &color = primitive["color"];
        if (!color.exists("r") || !color.exists("g") || !color.exists("b")) {
            std::cerr << "RegisterMaterial: " << mat << ": all color components not found" << std::endl;
            return true;
        }
        color.lookupValue("r", colorVec[0]);
        color.lookupValue("g", colorVec[1]);
        color.lookupValue("b", colorVec[2]);

        matName = mat + std::to_string(colorVec[0]) + ";"
                  + std::to_string(colorVec[1]) + ";"
                  + std::to_string(colorVec[2]);

        if (mat == "Lambertian") {
            std::shared_ptr<Texture> texture = getMaterialTexture(primitive, mat, matName);

            if (texture) {
                _materialMap[matName] = createMaterial<Lambertian>(texture);
            } else {
                _materialMap[matName] = createMaterial<Lambertian>(colorVec);
            }
        }
        if (mat == "DiffuseLight") {
            std::shared_ptr<Texture> texture = getMaterialTexture(primitive, mat, matName);

            if (texture) {
                _materialMap[matName] = createMaterial<DiffuseLight>(texture);
            } else {
                _materialMap[matName] = createMaterial<DiffuseLight>(colorVec);
            }
        }
        if (mat == "Isotropic") {
            std::shared_ptr<Texture> texture = getMaterialTexture(primitive, mat, matName);

            if (texture) {
                _materialMap[matName] = createMaterial<Isotropic>(texture);
            } else {
                _materialMap[matName] = createMaterial<Isotropic>(colorVec);
            }
        }
        if (mat == "Metal") {
            if (!primitive.exists("fuzz")) {
                std::cerr << "RegisterMaterial: " << mat << ": fuzz variable not found" << std::endl;
                return true;
            }
            primitive.lookupValue("fuzz", fuzz);
            matName += ";" + std::to_string(fuzz);
            _materialMap[matName] = createMaterial<Metal>(colorVec, fuzz);
        }
        return false;
    }
};
