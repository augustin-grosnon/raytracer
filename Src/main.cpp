/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** main
*/

#include "Main.hpp"

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Raytracer: command should be ./raytracer <path to scene file>";
        return 84;
    }

    rtx::Scene &scene = rtx::Scene::getInstance();

    try {
        if (scene.parse(argv[1]))
            return 84;
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 84;
    }

    if (!scene.getHasLights()) {
        std::cerr << "No light in config file" << std::endl;
        return 84;
    }

    try {
        scene.render();
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 84;
    }
    return 0;
}

// ?! Useless line for debugging or testing
// rtx::HittableList &world = scene.getWorld();

// auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));
// auto light = rtx::createMaterial<rtx::DiffuseLight>(rtx::Color(7, 7, 7));

//rtx::Matrix matrixTranslation;
//matrixTranslation.applyTranslation(rtx::Vec3(320, 0, 295));

// world.add(createHittable<rtx::UnlimitedCone>(rtx::Point3(140, 400.0, 200.0), white));
// world.add(createHittable<rtx::UnlimitedCylinder>(rtx::Point3(140, 400.0, 200.0), 100.0f, white));

//auto emat = createMaterial<rtx::Lambertian>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
//auto emat = createMaterial<rtx::DiffuseLight>(rtx::createTexture<rtx::ImageTexture>("Images/earthmap.jpg"));
//std::shared_ptr<rtx::Hittable> earth = createHittable<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat);
//world.add(earth);
