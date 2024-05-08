/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Quad.cpp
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
    void Scene::registerQuad(const libconfig::Setting &quad, Quad::Type type)
    {
        double x, y, z = 0;
        Point3 q;
        Vec3 u, v;
        std::string mat;
        std::string matName;

        for (auto &element : quad) {
            const std::string name(element.getName());
            if (name == "q" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                q = Point3(x, y, z);
            }
            if (name == "u" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                u = Vec3(x, y, z);
            }
            if (name == "v" && element.exists("x") && element.exists("y") && element.exists("z")) {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                v = Vec3(x, y, z);
            }
        }

        if (type == Quad::Type::STANDARD) {
            quad.lookupValue("material", mat);
            if (registerMaterial(quad, mat, matName))
                return;
            matName = mat == "light" ? mat : matName;
        } else
            _hasLights = true;

        const std::string newMatName = type == Quad::Type::STANDARD ? matName : "m";

        std::shared_ptr<Hittable> hittable = createHittable<Quad>(q, u, v, _materialMap[newMatName]);

        hittable = std::move(registerMatrices(quad, hittable));

        if (type == Quad::Type::STANDARD)
            getWorldPart(q.x(), q.y(), q.z()).add(hittable);
        else
            _lights.add(hittable);
    }
}
