/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** main
*/

#include "Camera.hpp"
#include "../Includes/Factory.hpp"
#include "../Includes/Sphere.hpp"
#include "../Includes/Scene.hpp"
#include "BvhNode.hpp"
#include "ConstantMedium.hpp"
#include "Hittable.hpp"
#include "HittableList.hpp"
#include "Material.hpp"
#include "Quad.hpp"
#include "Sphere.hpp"
#include "Texture.hpp"

int main(void)
{
    Scene scene;

    scene.parse();

    HittableList &world = scene.getWorld();

    auto red = createMaterial<Lambertian>(Color(.65, .05, .05));
    auto yellow = createMaterial<Lambertian>(Color(1, 1, 0.5));
    auto white = createMaterial<Lambertian>(Color(0.7, 0.7, 0.7));
    auto green = createMaterial<Lambertian>(Color(.12, .45, .15));
    auto light = createMaterial<DiffuseLight>(Color(15, 15, 15));
    auto glass = createMaterial<Dielectric>(1.5);

    world.add(createHittable<Quad>(Point3(555,0,0), Vec3(0,0,555), Vec3(0,555,0), glass)); // right
    world.add(createHittable<Quad>(Point3(0,0,555), Vec3(0,0,-555), Vec3(0,555,0), glass)); // left
    world.add(createHittable<Quad>(Point3(0,555,0), Vec3(555,0,0), Vec3(0,0,555), red)); // haut
    world.add(createHittable<Quad>(Point3(0,0,555), Vec3(555,0,0), Vec3(0,0,-555), glass)); // bas
    world.add(createHittable<Quad>(Point3(555,0,555), Vec3(-555,0,0), Vec3(0,555,0), yellow)); // fond

    world.add(createHittable<Quad>(Point3(213,554,227), Vec3(130,0,0), Vec3(0,0,105), light));

    std::shared_ptr<Hittable> box1 = box(Point3(0,0,0), Point3(165,330,165), white);
    box1 = std::make_shared<RotateY>(box1, 15);
    box1 = std::make_shared<Translate>(box1, Vec3(265,0,295));
    world.add(box1);

    //world.add(createHittable<Sphere>(Point3(190,90,190), 90, glass));

    HittableList lights;
    //auto m = std::shared_ptr<Material>();
    auto m = createMaterial<Material>();
    lights.add(createHittable<Quad>(Point3(343,554,332), Vec3(-130,0,0), Vec3(0,0,-105), m));
    //lights.add(std::make_shared<Sphere>(Point3(190, 90, 190), 90, m));

    //std::shared_ptr<Hittable> boxLight = box(Point3(0,0,0), Point3(165,330,165), m);
    //boxLight = std::make_shared<RotateY>(box1, 15);
    //boxLight = std::make_shared<Translate>(box1, Vec3(265,0,295));
    //lights.add(boxLight);

    Camera &cam = scene.getCamera();

    cam.aspectRatio      = 1.0;
    cam.imageWidth       = 200;
    cam.samplesPerPixel  = 200;
    cam.maxDepth         = 50;
    cam.background       = Color(0,0,0);

    cam.vfov     = 40;
    cam.lookfrom = Point3(278, 278, -800);
    cam.lookat   = Point3(278, 278, 0);
    cam.vup      = Vec3(0, 1, 0);

    cam.defocusAngle = 0;

    cam.render(world, lights);

    return 0;
}
