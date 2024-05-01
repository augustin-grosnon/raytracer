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

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Raytracer: command should be ./raytracer <path to scene file>";
        return 84;
    }

    raytracer::Scene scene;

    if (scene.parse(argv[1]))
        return 84;

    raytracer::HittableList &world = scene.getWorld();

    auto white = raytracer::createMaterial<raytracer::Lambertian>(raytracer::Color(0.7, 0.7, 0.7));
    auto light = std::make_shared<raytracer::DiffuseLight>(raytracer::Color(7, 7, 7));

    std::shared_ptr<raytracer::Hittable> box1 = box(raytracer::Point3(0,0,0), raytracer::Point3(165,330,165), light);
    box1 = applyTransformation<raytracer::RotateY>(box1, 15);
    box1 = applyTransformation<raytracer::Translate>(box1, raytracer::Vec3(265, 0, 295));
    world.add(box1);

    raytracer::Camera &cam = scene.getCamera();
    cam.vup = raytracer::Vec3(0, 1, 0);
    cam.defocusAngle = 0;

    scene.render();
    return 0;
}
