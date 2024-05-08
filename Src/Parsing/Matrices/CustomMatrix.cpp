/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** CustomMatrix.cpp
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
#include "../../../Includes/Math/Matrix/Matrix.hpp"

namespace rtx
{
    std::shared_ptr<Hittable> Scene::registerTranslationMatrix(const libconfig::Setting &primitive, std::shared_ptr<Hittable> hittable)
    {
        Vec3 posVec;
        static const std::string nameToFind = "Don't know"; // ! ???

        if (!primitive.exists(nameToFind)) {
            std::cerr << "Scene: Failed to apply translationMatrix: " << nameToFind << " not found" << std::endl;
            return hittable;
        }

        const libconfig::Setting &position = primitive[nameToFind.c_str()];
        position.lookupValue("x", posVec[0]);
        position.lookupValue("y", posVec[1]);
        position.lookupValue("z", posVec[2]);

        Matrix matrix;

        matrix.applyTranslation(posVec);

        return hittable->applyTransformation(matrix);
    }
};
