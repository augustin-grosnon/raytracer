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

    //rtx::HittableList &world = scene.getWorld();

    //auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));

    //world.add(createMaterial<rtx::Triangle>(
    //        rtx::Point3(190, 90, 110),
    //        rtx::Point3(150, 140, 160),
    //        rtx::Point3(140, 40, 60),
    //        white
    //        ));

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

//auto white = rtx::createMaterial<rtx::Lambertian>(rtx::Color(0.7, 0.7, 0.7));
//auto light = rtx::createMaterial<rtx::DiffuseLight>(rtx::Color(7, 7, 7));

//auto emat = createMaterial<rtx::Lambertian>(rtx::createTexture<rtx::ImageTexture>("Assets/Images/earthmap.jpg"));
//auto emat = createMaterial<rtx::DiffuseLight>(rtx::createTexture<rtx::ImageTexture>("Assets/Images/earthmap.jpg"));
