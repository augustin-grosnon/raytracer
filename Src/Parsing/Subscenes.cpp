/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** registerSubscenes.cpp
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

namespace fs = std::filesystem;

namespace rtx
{
    void Scene::registerSubscenes(const libconfig::Setting &setting)
    {
        for (int i = 0; i < setting.getLength(); ++i) {
            const libconfig::Setting &subscenePath = setting[i];
            std::string subsceneFilepath;
            if (subscenePath.lookupValue("file", subsceneFilepath)) {
                if (fs::exists(subsceneFilepath)) {
                    libconfig::Config subsceneConfig;
                    try {
                        subsceneConfig.readFile(subsceneFilepath.c_str());
                        const libconfig::Setting &primitivesSetting = subsceneConfig.lookup("primitives");
                        registerPrimitives(primitivesSetting);
                    } catch (const libconfig::FileIOException &exception) {
                        std::cerr << "Couldn't open subscene file: " << subsceneFilepath << std::endl;
                    } catch (const libconfig::ParseException &exception) {
                        std::cerr << "Couldn't parse subscene file: " <<
                                  exception.getFile() << ":" << exception.getLine() << " - " <<
                                  exception.getError() << std::endl;
                    }
                } else {
                    std::cerr << "Subscene file not found: " << subsceneFilepath << std::endl;
                }
            }
        }
    }
};
