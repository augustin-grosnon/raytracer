/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Scene.c
*/

#include "Camera.hpp"
#include "../Includes/Factory.hpp"
#include "../Includes/Sphere.hpp"
#include "../Includes/Scene.hpp"

Scene::Scene()
    : types {
        "TypeNone",
        "TypeInt",
        "TypeInt64",
        "TypeFloat",
        "TypeString",
        "TypeBoolean",
        "TypeGroup",
        "TypeArray",
        "TypeList"
    },
    glass(std::move(createMaterial<Dielectric>(1.5))) {}

Scene::~Scene() {}

void Scene::parseElementPerName(const libconfig::Setting &element)
{
     const std::string name(element.getName());

     if (name == "camera")
         registerCamera(element);
     if (name == "primitives")
         registerPrimitives(element);
}

void Scene::parseElementType(const libconfig::Setting &element)
{
    std::string typeStr = types[element.getType()];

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

void Scene::parse()
{
    try {
        cfg.readFile("./scenes/demo_sphere.cfg");
    } catch (const libconfig::FileIOException &exception) {
        std::cerr << "Couldn't open scene file" << std::endl;
    } catch (const libconfig::ParseException &exception) {
        std::cerr << "Couldn't parse scene file: " <<
            exception.getFile() << ":" << exception.getLine() << " - " <<
            exception.getError() << std::endl;
    }
    parseRecursive(cfg.getRoot());
}
