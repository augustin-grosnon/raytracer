/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Scene.c
*/

#include "Camera.hpp"
#include "../../Includes/Factory.hpp"
#include "../../Includes/Sphere.hpp"
#include "Quad.hpp"
#include "../../Includes/Scene.hpp"

namespace rtx
{
    Scene &Scene::getInstance()
    {
        static Scene instance;

        return instance;
    }

    Scene::Scene()
        : hasLights(false)
    {
        availableSfmlKeys["o"] = sf::Keyboard::Key::O;
        availableSfmlKeys["e"] = sf::Keyboard::Key::E;
        availableSfmlKeys["u"] = sf::Keyboard::Key::U;
        availableSfmlKeys["i"] = sf::Keyboard::Key::I;
        availableSfmlKeys["z"] = sf::Keyboard::Key::Z;
        availableSfmlKeys["q"] = sf::Keyboard::Key::Q;
        availableSfmlKeys["s"] = sf::Keyboard::Key::S;
        availableSfmlKeys["d"] = sf::Keyboard::Key::D;
    }

    Scene::~Scene() {}

    void Scene::render()
    {
        camera.render(world, lights);
    }

    void Scene::parseElementPerName(const libconfig::Setting &element)
    {
        const std::string name(element.getName());

        if (name == "image")
            registerImage(element);
        if (name == "camera")
            registerCamera(element);
        if (name == "primitives")
            registerPrimitives(element);
        if (name == "subscenes")
            registerSubscenes(element);
    }

    void Scene::parseElementType(const libconfig::Setting &element)
    {
        switch (element.getType()) {
            case libconfig::Setting::TypeInt:
                //std::cout << element.getName() << " is int" << std::endl;
                break;
            case libconfig::Setting::TypeInt64:
                //std::cout << element.getName() << " is int64" << std::endl;
                break;
            case libconfig::Setting::TypeFloat:
                //std::cout << element.getName() << " is float" << std::endl;
                break;
            case libconfig::Setting::TypeString:
                //std::cout << element.getName() << " is string" << std::endl;
                break;
            case libconfig::Setting::TypeBoolean:
                //std::cout << element.getName() << " is bool" << std::endl;
                break;
            default:
                parseElementPerName(element);
        }
    }

    void Scene::parseRecursive(const libconfig::Setting &root)
    {
        int length = root.getLength();

        for (int i = 0; i < length; i += 1) {
            const libconfig::Setting &pair = root[i];
            parseElementType(pair);
            if (pair.isGroup() || pair.isArray())
                parseRecursive(pair);
            if (pair.isList() && pair.getLength() > 0) {
                parseRecursive(pair[0]);
            }
        }
    }

    std::string Scene::getFileName() const
    {
        return fileName;
    }

    void Scene::parse()
    {
        if (!fileName.size())
            return;

        HittableList tempWorld = world;
        HittableList tempLights = lights;

        world = HittableList();
        lights = HittableList();

        hasLights = false;
        parse(fileName);

        if (!hasLights) {
            std::cerr << "no light in newly loaded scene" << std::endl;
            // ! do not throw, we want to inform but to keep it running

            world = tempWorld;
            lights = tempLights;
        }
    }

    bool Scene::parse(const std::string &sceneFilepath)
    {
        fileName = sceneFilepath;
        try {
            cfg.readFile(sceneFilepath.c_str());
        } catch (const libconfig::FileIOException &exception) {
            std::cerr << "Couldn't open scene file" << std::endl;
            return true;
        } catch (const libconfig::ParseException &exception) {
            std::cerr << "Couldn't parse scene file: " <<
                exception.getFile() << ":" << exception.getLine() << " - " <<
                exception.getError() << std::endl;
            return true;
        }
        parseRecursive(cfg.getRoot());
        return false;
    }

    bool Scene::getHasLights() const
    {
        return hasLights;
    }
};
