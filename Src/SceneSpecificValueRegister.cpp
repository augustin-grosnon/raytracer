/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** SceneSpecificValueRegister.cpp
*/

#include "../Includes/Camera.hpp"
#include "../Includes/Factory.hpp"
#include "../Includes/Sphere.hpp"
#include "../Includes/Quad.hpp"
#include "../Includes/Scene.hpp"
#include "Dielectric.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"

namespace fs = std::filesystem;

namespace rtx
{
    void Scene::registerImage(const libconfig::Setting &image)
    {
        if (image.exists("background")) {
            const libconfig::Setting &background = image["background"];

            double r = 0;
            double g = 0;
            double b = 0;

            background.lookupValue("r", r);
            background.lookupValue("g", g);
            background.lookupValue("b", b);
            camera.background = Color(r, g, b);
        }

        if (image.exists("aspectRatio"))
            image.lookupValue("aspectRatio", camera.aspectRatio);

        if (image.exists("imageWidth"))
            image.lookupValue("imageWidth", camera.imageWidth);

        if (image.exists("samplesPerPixel"))
            image.lookupValue("samplesPerPixel", camera.samplesPerPixel);

        if (image.exists("maxDepth"))
            image.lookupValue("maxDepth", camera.maxDepth);

        if (image.exists("lowResFilter")) {
            const libconfig::Setting &lowResFilter = image["lowResFilter"];

            lowResFilter.lookupValue("a", camera.lowResFilterOn);
            lowResFilter.lookupValue("t", camera.lowResThreshold);
        }

        if (image.exists("adaptativeSupersampling")) {
            const libconfig::Setting &adaptativeSupersampling = image["adaptativeSupersampling"];

            adaptativeSupersampling.lookupValue("a", camera.adaptativeSupersamplingOn);
            adaptativeSupersampling.lookupValue("t", camera.adaptativeSupersamplingThreshold);
        }

        image.lookupValue("sfmlDisplay", camera.sfmlDisplay);
    }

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
                camera.lookfrom = Point3(x, y, z);
            }
            if (name == "observation_position") {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                camera.lookat = Point3(x, y, z);
            }
            if (name == "rotation") {
                element.lookupValue("x", x);
                element.lookupValue("y", y);
                element.lookupValue("z", z);
                // TODO: fulfill camera rotation
            }
        }
        cameraLib.lookupValue("fieldOfView", camera.vfov);
    }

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

    bool Scene::registerMaterial(const std::string &mat)
    {
        if (materialMap.find(mat) != materialMap.end())
            return false;
        if (mat == "glass") {
            materialMap[mat] = createMaterial<Dielectric>(1.5);
            return false;
        }
        if (mat == "red") {
            materialMap[mat] = createMaterial<Lambertian>(Color(.65, .05, .05));
            return false;
        }
        if (mat == "yellow") {
            materialMap[mat] = createMaterial<Lambertian>(Color(1, 1, 0.5));
            return false;
        }
        if (mat == "light") {
            materialMap[mat] = createMaterial<DiffuseLight>(Color(15, 15, 15));
            return false;
        }
        if (mat == "m") {
            materialMap[mat] = createMaterial<Material>();
            return false;
        }
        std::cerr << "Scene: Failed to create material \"" << mat << "\" (name not known)" << std::endl;
        return true;
    }

    void Scene::registerSphere(const libconfig::Setting &sphere)
    {
        double x = 0;
        double y = 0;
        double z = 0;
        double radius = 0;
        std::string mat;

        if (!sphere.exists("x") || !sphere.exists("y") || !sphere.exists("z")
            || !sphere.exists("r") || !sphere.exists("material"))
            return;

        sphere.lookupValue("x", x);
        sphere.lookupValue("y", y);
        sphere.lookupValue("z", z);
        sphere.lookupValue("r", radius);
        sphere.lookupValue("material", mat);
        if (registerMaterial(mat))
            return;
        world.add(createHittable<Sphere>(Point3(x, y, z), radius, materialMap[mat]));
    }

    void Scene::registerQuad(const libconfig::Setting &quad, Quad::Type type)
    {
        double x, y, z = 0;
        Point3 q;
        Vec3 u, v;
        std::string mat = type == Quad::Type::STANDARD ? "" : "m";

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

        quad.lookupValue("material", mat);
        if (registerMaterial(mat))
            return;
        if (type == Quad::Type::STANDARD)
            world.add(createHittable<Quad>(q, u, v, materialMap[mat]));
        else {
            lights.add(createHittable<Quad>(q, u, v, materialMap[mat]));
            hasLights = true;
        }
    }
};
