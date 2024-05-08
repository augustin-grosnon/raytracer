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
#include "Cone.hpp"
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

    rtx::Matrix matrixTranslation;

    matrixTranslation.applyTranslation(rtx::Vec3(320, 0, 295));

    //std::shared_ptr<rtx::Hittable> box1 = createHittable<rtx::Box>(rtx::Point3(0, 0, 0), rtx::Point3(165, 330, 165), white);
    //box1 = box1->applyTransformation(matrixTranslation);
    //world.add(box1);

    // world.add(createHittable<rtx::Cylinder>(rtx::Point3(140.0, 10.0, 250.0), 100.f, rtx::Point3(0.0, 100.0, 0.0), white));
    // world.add(createHittable<rtx::Cone>(rtx::Point3(360.0, 10.0, 250.0), 4.f, 200.f, white));
    rtx::Camera &cam = scene.getCamera();
    cam._vup = rtx::Vec3(0, 1, 0);
    cam._defocusAngle = 0;

    //auto emat = createMaterial<rtx::Lambertian>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
    auto emat = createMaterial<rtx::DiffuseLight>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
    std::shared_ptr<rtx::Hittable> earth = createHittable<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat);
    world.add(earth);

    scene.render();
    return 0;
}
