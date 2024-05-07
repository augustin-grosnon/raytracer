/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** registerImage.cpp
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
#include "LibraryHandler.hpp"

namespace fs = std::filesystem;

namespace rtx
{
    std::unique_ptr<LibraryHandler> loadPlugin(const std::string &pluginPath)
    {
        LibraryHandler handler(pluginPath);

        if (!handler.isOpen()) {
            std::cerr << "Failed to open plugin: " << handler.getLastError() << std::endl;
            return nullptr;
        }

        auto entryPoint = handler.getSymbol<std::unique_ptr<IPlugin>>("entryPoint");

        if (!entryPoint) {
            std::cerr << "Failed to retrieve entry point symbol from plugin" << std::endl;
            return nullptr;
        }

        return std::make_unique<LibraryHandler>(pluginPath);
    }

    void Scene::parsePlugins(const libconfig::Setting &pluginsConfig)
    {
        for (int i = 0; i < pluginsConfig.getLength(); ++i) {
            const libconfig::Setting &plugin = pluginsConfig[i];
            std::string pluginName;
            if (!plugin.lookupValue("name", pluginName)) {
                std::cerr << "Missing name for plugin in configuration" << std::endl;
                continue;
            }

            std::string pluginPath = "plugins/bin/" + pluginName;

            double pluginThreshold = 0.0;
            plugin.lookupValue("threshold", pluginThreshold);

            auto loadedPlugin = loadPlugin(pluginPath);

            if (loadedPlugin) {
                camera.filterPlugins.emplace_back(std::move(loadedPlugin), pluginThreshold);
            } else {
                std::cerr << "Failed to load plugin: " << pluginName << std::endl;
            }
        }
    }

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

        if (image.exists("automaticReload"))
            image.lookupValue("automaticReload", camera.automaticReload);

        if (image.exists("plugins")) {
            const libconfig::Setting &plugins = image["plugins"];
            parsePlugins(plugins);
        }

        if (image.exists("adaptativeSupersampling")) {
            const libconfig::Setting &adaptativeSupersampling = image["adaptativeSupersampling"];

            adaptativeSupersampling.lookupValue("a", camera.adaptativeSupersamplingOn);
            adaptativeSupersampling.lookupValue("t", camera.adaptativeSupersamplingThreshold);
        }

        image.lookupValue("sfmlDisplay", camera.sfmlDisplay);

        if (image.exists("sfmlKeys")) {
            const libconfig::Setting &sfmlKeys = image["sfmlKeys"];

            if (sfmlKeys.exists("front") && sfmlKeys.exists("back") && sfmlKeys.exists("left") && sfmlKeys.exists("right")) {
                std::string front = sfmlKeys.lookup("front");
                std::string back = sfmlKeys.lookup("back");
                std::string left = sfmlKeys.lookup("left");
                std::string right = sfmlKeys.lookup("right");

                if (availableSfmlKeys.contains(front))
                    camera.sfmlKeys[0] = availableSfmlKeys[front];
                if (availableSfmlKeys.contains(back))
                    camera.sfmlKeys[1] = availableSfmlKeys[back];
                if (availableSfmlKeys.contains(left))
                    camera.sfmlKeys[2] = availableSfmlKeys[left];
                if (availableSfmlKeys.contains(right))
                    camera.sfmlKeys[3] = availableSfmlKeys[right];
            }
        }
    }
};
