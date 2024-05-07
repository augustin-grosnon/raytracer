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
#include "Metal.hpp"
#include "Isotropic.hpp"
#include "ImageTexture.hpp"
#include "CheckerTexture.hpp"
#include "SolidColor.hpp"
#include "NoiseTexture.hpp"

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

    bool Scene::registerDielectric(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        double intensity = 0;

        if (!primitive.exists("intensity")) {
            std::cerr << "RegisterMaterial: Dielectric: intensity variable not found" << std::endl;
            return true;
        }
        primitive.lookupValue("intensity", intensity);
        matName = mat + std::to_string(intensity);
        materialMap[matName] = createMaterial<Dielectric>(intensity);
        return false;
    }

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
                materialMap[matName] = createMaterial<Lambertian>(texture);
            } else {
                materialMap[matName] = createMaterial<Lambertian>(colorVec);
            }
        }
        if (mat == "DiffuseLight") {
            std::shared_ptr<Texture> texture = getMaterialTexture(primitive, mat, matName);

            if (texture) {
                materialMap[matName] = createMaterial<DiffuseLight>(texture);
            } else {
                materialMap[matName] = createMaterial<DiffuseLight>(colorVec);
            }
        }
        if (mat == "Isotropic") {
            std::shared_ptr<Texture> texture = getMaterialTexture(primitive, mat, matName);

            if (texture) {
                materialMap[matName] = createMaterial<Isotropic>(texture);
            } else {
                materialMap[matName] = createMaterial<Isotropic>(colorVec);
            }
        }
        if (mat == "Metal") {
            if (!primitive.exists("fuzz")) {
                std::cerr << "RegisterMaterial: " << mat << ": fuzz variable not found" << std::endl;
                return true;
            }
            primitive.lookupValue("fuzz", fuzz);
            matName += ";" + std::to_string(fuzz);
            materialMap[matName] = createMaterial<Metal>(colorVec, fuzz);
        }
        return false;
    }

    std::shared_ptr<Texture> Scene::getMaterialTexture(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        std::shared_ptr<Texture> texturePtr = nullptr;

        if (primitive.exists("texture")) {
            const libconfig::Setting &textureSetting = primitive["texture"];
            matName += "texture";

            if (textureSetting.exists("type")) {
                matName += "type";

                std::string textureType;
                textureSetting.lookupValue("type", textureType);

                if (textureType == "color") {
                    matName += "color";

                    Color color;
                    if (textureSetting.exists("color")) {
                        const libconfig::Setting &colorSetting = textureSetting["color"];
                        if (colorSetting.exists("r") && colorSetting.exists("g") && colorSetting.exists("b")) {
                            colorSetting.lookupValue("r", color[0]);
                            colorSetting.lookupValue("g", color[1]);
                            colorSetting.lookupValue("b", color[2]);
                            texturePtr = std::make_shared<SolidColor>(color);
                        }

                        matName += std::to_string(color[0]) + ";"
                        + std::to_string(color[1]) + ";"
                        + std::to_string(color[2]);
                    }
                } else if (textureType == "checker") {
                    matName += "checker";

                    double scale;
                    if (textureSetting.exists("scale") && textureSetting.exists("even") && textureSetting.exists("odd")) {
                        const libconfig::Setting &evenSetting = textureSetting["even"];
                        const libconfig::Setting &oddSetting = textureSetting["odd"];
                        std::shared_ptr<Texture> evenTex = getMaterialTexture(evenSetting, mat, matName);
                        std::shared_ptr<Texture> oddTex = getMaterialTexture(oddSetting, mat, matName);

                        textureSetting.lookupValue("scale", scale);

                        matName += std::to_string(scale) + "even" + "odd";

                        texturePtr = std::make_shared<CheckerTexture>(scale, evenTex, oddTex);
                    } else if (textureSetting.exists("scale") && textureSetting.exists("c1") && textureSetting.exists("c2")) {
                        Color evenColor;
                        Color oddColor;

                        const libconfig::Setting &c1Setting = textureSetting["c1"];
                        const libconfig::Setting &c2Setting = textureSetting["c2"];

                        if (c1Setting.exists("r") && c1Setting.exists("g") && c1Setting.exists("b")) {
                            c1Setting.lookupValue("r", evenColor[0]);
                            c1Setting.lookupValue("g", evenColor[1]);
                            c1Setting.lookupValue("b", evenColor[2]);
                        }

                        if (c2Setting.exists("r") && c2Setting.exists("g") && c2Setting.exists("b")) {
                            c2Setting.lookupValue("r", oddColor[0]);
                            c2Setting.lookupValue("g", oddColor[1]);
                            c2Setting.lookupValue("b", oddColor[2]);
                        }

                        matName += std::to_string(evenColor[0]) + ";"
                        + std::to_string(evenColor[1]) + ";"
                        + std::to_string(evenColor[2]);

                        matName += std::to_string(oddColor[0]) + ";"
                        + std::to_string(oddColor[1]) + ";"
                        + std::to_string(oddColor[2]);

                        textureSetting.lookupValue("scale", scale);

                        matName += "scale";

                        texturePtr = std::make_shared<CheckerTexture>(scale, evenColor, oddColor);
                    }
                } else if (textureType == "perlin") {
                    matName += "perlin";

                    double scale;
                    int type = -1;
                    if (textureSetting.exists("scale")) {
                        textureSetting.lookupValue("scale", scale);
                        if (textureSetting.exists("t"))
                            textureSetting.lookupValue("t", type);

                        matName += std::to_string(scale);
                        matName += std::to_string(type);

                        texturePtr = std::make_shared<NoiseTexture>(scale, type);
                    }
                }
            } else if (textureSetting.exists("path")) {
                std::string texturePath;
                textureSetting.lookupValue("path", texturePath);

                matName += texturePath;

                texturePtr = std::make_shared<ImageTexture>(texturePath);
            }
        }

        return texturePtr;
    }

    bool Scene::registerMaterial(const libconfig::Setting &primitive, const std::string &mat, std::string &matName)
    {
        if (materialMap.find(mat) != materialMap.end())
            return false;
        if (mat == "Dielectric")
            return registerDielectric(primitive, mat, matName);
        if (mat == "Lambertian" || "DiffuseLight" || "Metal" || "Isotropic")
            return colorBasedMaterial(primitive, mat, matName);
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
        std::string matName;

        if (!sphere.exists("x") || !sphere.exists("y") || !sphere.exists("z")
            || !sphere.exists("r") || !sphere.exists("material"))
            return;

        sphere.lookupValue("x", x);
        sphere.lookupValue("y", y);
        sphere.lookupValue("z", z);
        sphere.lookupValue("r", radius);
        sphere.lookupValue("material", mat);
        if (registerMaterial(sphere, mat, matName))
            return;

        world.add(createHittable<Sphere>(Point3(x, y, z), radius, materialMap[matName]));
        // world.add(createHittable<Sphere>(Point3(x, y, z), radius, materialMap[matName], std::make_shared<ImageTexture>("Images/normalMap.png")));
    }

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
            // world.add(createHittable<Quad>(q, u, v, materialMap[matName]));

            // world.add(createHittable<Quad>(q, u, v, materialMap[matName], std::make_shared<ImageTexture>("Images/normalMap.png")));
        } else {
            lights.add(createHittable<Quad>(q, u, v, materialMap["m"]));
            hasLights = true;
        }
    }
};
