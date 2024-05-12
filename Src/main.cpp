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

// --- OBJ ---

// rtx::HittableList &world = scene.getWorld();
//
//rtx::Matrix matrix;
//    matrix.applyTranslation(rtx::Vec3(190, 90, 100));
//
//    rtx::Obj obj("./Assets/OBJs/halflifeCrowbar.obj", white);
//
//    for (auto &t : obj._triangles) {
//        world.add(createMaterial<rtx::Triangle>(t.p[0] + rtx::Point3(-10, 10, 10),
//                                                t.p[1] + rtx::Point3(10, -10, 10),
//                                                t.p[2] + rtx::Point3(10, 10, -10),
//                                                white));
//    }

// --- MISC ---

//rtx::Matrix matrixTranslation;
//matrixTranslation.applyTranslation(rtx::Vec3(320, 0, 295));

//auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));
//auto light = rtx::createMaterial<rtx::DiffuseLight>(rtx::Color(7, 7, 7));

// world.add(createHittable<rtx::UnlimitedCone>(rtx::Point3(140, 400.0, 200.0), white));
// world.add(createHittable<rtx::UnlimitedCylinder>(rtx::Point3(140, 400.0, 200.0), 100.0f, white));

//auto emat = createMaterial<rtx::Lambertian>(rtx::createTexture<rtx::ImageTexture>("Assets/Images/earthmap.jpg"));
//auto emat = createMaterial<rtx::DiffuseLight>(rtx::createTexture<rtx::ImageTexture>("Assets/Images/earthmap.jpg"));
//std::shared_ptr<rtx::Hittable> earth = createHittable<rtx::Sphere>(rtx::Point3(400, 90, 190), 100, emat);
//world.add(earth);
