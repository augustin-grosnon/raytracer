/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** main
*/

#include "Camera.hpp"
#include "Sphere.hpp"
#include "Quad.hpp"
#include "Scene.hpp"
#include "BvhNode.hpp"
#include "ConstantMedium.hpp"
#include "Hittable.hpp"
#include "HittableList.hpp"
#include "Material.hpp"
#include "Sphere.hpp"
#include "Texture.hpp"
#include "Cylinder.hpp"
#include "UnlimitedCylinder.hpp"
#include "Cone.hpp"
#include "UnlimitedCone.hpp"
#include "RotateY.hpp"
#include "Translate.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "ImageTexture.hpp"
#include "Math/Matrix/Matrix.hpp"
#include "Box.hpp"
#include "Factory.hpp"
#include <SFML/Graphics.hpp>
#include <SFML/System.hpp>
#include <SFML/Window.hpp>

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Raytracer: command should be ./raytracer <path to scene file>";
        return 84;
    }

    rtx::Scene &scene = rtx::Scene::getInstance();

    if (scene.parse(argv[1]))
        return 84;

    if (!scene.getHasLights()) {
        std::cerr << "No light in config file" << std::endl;
        return 84;
    }

    rtx::HittableList &world = scene.getWorld();

    auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));
    auto light = rtx::createMaterial<rtx::DiffuseLight>(rtx::Color(7, 7, 7));

    //rtx::Matrix matrixTranslation;
    //matrixTranslation.applyTranslation(rtx::Vec3(320, 0, 295));

    world.add(createHittable<rtx::UnlimitedCylinder>(rtx::Point3(140, 400.0, 200.0), 100.0f, white));
    // world.add(createHittable<rtx::UnlimitedCone>(rtx::Point3(140, 400.0, 200.0), white));

    //auto emat = createMaterial<rtx::Lambertian>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
    //auto emat = createMaterial<rtx::DiffuseLight>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
    //std::shared_ptr<rtx::Hittable> earth = createHittable<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat);
    //world.add(earth);

    scene.render();
    return 0;
}
