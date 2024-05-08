/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** main
*/

#include "Camera.hpp"
#include "../Includes/Factory.hpp"
#include "../Includes/Sphere.hpp"
#include "Quad.hpp"
#include "../Includes/Scene.hpp"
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
#include "../Includes/Math/Matrix/Matrix.hpp"
#include "../Includes/Box.hpp"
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
    rtx::Matrix matrixRotation;
    rtx::Matrix matrixScale;
    rtx::Matrix matrixMinus;
    rtx::Matrix matrixShearing;

    matrixTranslation.applyTranslation(rtx::Vec3(320, 0, 295));
    matrixRotation.applyRotationY(15);
    matrixScale.applyScale(rtx::Vec3(1, 1, 1));
    matrixMinus.applyScale(rtx::Vec3(0.3, 0.3, 1));
    matrixShearing.applyShearX(0.5, 0.5);

    // std::shared_ptr<rtx::Hittable> box1 = std::make_shared<rtx::Box>(rtx::Point3(0, 0, 0), rtx::Point3(165,330,165), white);
    // box1 = box1->applyTransformation(matrixTranslation);
    // box1 = box1->applyTransformation(matrixScale);
    // world.add(box1);

    // world.add(createHittable<rtx::Cylinder>(rtx::Point3(140.0, 10.0, 250.0), 100.f, rtx::Point3(0.0, 100.0, 0.0), white));
    // world.add(createHittable<rtx::Cone>(rtx::Point3(360.0, 10.0, 250.0), 4.f, 200.f, white));
    rtx::Camera &cam = scene.getCamera();
    cam._vup = rtx::Vec3(0, 1, 0);
    cam._defocusAngle = 0;

    //auto emat = std::make_shared<rtx::Lambertian>(std::make_shared<rtx::ImageTexture>("Images/earthmap.jpg"));
    // auto emat = std::make_shared<rtx::DiffuseLight>(std::make_shared<rtx::ImageTexture>("Images/earthmap.jpg"));
    // std::shared_ptr<rtx::Hittable> earth = std::make_shared<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat);
    // world.add(earth);

    scene.render();
    return 0;
}
