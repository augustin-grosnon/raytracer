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

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Raytracer: command should be ./raytracer <path to scene file>";
        return 84;
    }

    Scene scene;

    if (scene.parse(argv[1]))
        return 84;

    HittableList &world = scene.getWorld();

    auto white = createMaterial<Lambertian>(Color(0.7, 0.7, 0.7));
    auto light = std::make_shared<DiffuseLight>(Color(7, 7, 7));

    std::shared_ptr<Hittable> box1 = box(Point3(0,0,0), Point3(165,330,165), light);
    box1 = applyTransformation<RotateY>(box1, 15);
    box1 = applyTransformation<Translate>(box1, Vec3(265, 0, 295));
    world.add(box1);

    Camera &cam = scene.getCamera();
    cam.vup = Vec3(0, 1, 0);
    cam.defocusAngle = 0;

    scene.render();
    return 0;
}
