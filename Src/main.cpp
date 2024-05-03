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
#include "RotateY.hpp"
#include "Translate.hpp"
#include "Lambertian.hpp"
#include "DiffuseLight.hpp"
#include "ImageTexture.hpp"

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Raytracer: command should be ./raytracer <path to scene file>";
        return 84;
    }

    rtx::Scene scene;

    if (scene.parse(argv[1]))
        return 84;

    if (!scene.getHasLights()) {
        std::cerr << "No light in config file" << std::endl;
        return 84;
    }

    rtx::HittableList &world = scene.getWorld();

    auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));
    auto light = std::make_shared<rtx::DiffuseLight>(rtx::Color(7, 7, 7));

    // std::shared_ptr<rtx::Hittable> box1 = rtx::Quad::box(rtx::Point3(0,0,0), rtx::Point3(165,330,165), light);
    // box1 = applyTransformation<rtx::RotateY>(box1, 15);
    // box1 = applyTransformation<rtx::Translate>(box1, rtx::Vec3(265, 0, 295));
    // world.add(box1);

    rtx::Camera &cam = scene.getCamera();
    cam.vup = rtx::Vec3(0, 1, 0);
    cam.defocusAngle = 0;

    // auto emat = std::make_shared<rtx::Lambertian>(std::make_shared<rtx::ImageTexture>("Images/earthmap.jpg"));
    // auto emat = std::make_shared<rtx::DiffuseLight>(std::make_shared<rtx::ImageTexture>("Images/earthmap.jpg"));
    // world.add(std::make_shared<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat));

    scene.render();
    return 0;
}
