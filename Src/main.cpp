/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** main
*/

#include "utils.hpp"
#include "BvhNode.hpp"
#include "Camera.hpp"
#include "ConstantMedium.hpp"
#include "Hittable.hpp"
#include "HittableList.hpp"
#include "Material.hpp"
#include "Quad.hpp"
#include "Sphere.hpp"
#include "Texture.hpp"

#define WHITE_COLOR Color(0.7, 0.7, 0.7)

int main(void)
{
    HittableList world;

    auto red = std::make_shared<Lambertian>(Color(.65, .05, .05));
    auto yellow = std::make_shared<Lambertian>(Color(1, 1, 0.5));
    auto white = std::make_shared<Lambertian>(WHITE_COLOR);
    auto green = std::make_shared<Lambertian>(Color(.12, .45, .15));
    auto light = std::make_shared<DiffuseLight>(Color(15, 15, 15));
    auto glass = std::make_shared<Dielectric>(1.5);

    world.add(std::make_shared<Quad>(Point3(555,0,0), Vec3(0,0,555), Vec3(0,555,0), glass)); // right
    world.add(std::make_shared<Quad>(Point3(0,0,555), Vec3(0,0,-555), Vec3(0,555,0), glass)); // left
    world.add(std::make_shared<Quad>(Point3(0,555,0), Vec3(555,0,0), Vec3(0,0,555), red)); // haut
    world.add(std::make_shared<Quad>(Point3(0,0,555), Vec3(555,0,0), Vec3(0,0,-555), glass)); // bas
    world.add(std::make_shared<Quad>(Point3(555,0,555), Vec3(-555,0,0), Vec3(0,555,0), yellow)); // fond

    world.add(std::make_shared<Quad>(Point3(213,554,227), Vec3(130,0,0), Vec3(0,0,105), light));

    std::shared_ptr<Hittable> box1 = box(Point3(0,0,0), Point3(165,330,165), white);
    box1 = std::make_shared<RotateY>(box1, 15);
    box1 = std::make_shared<Translate>(box1, Vec3(265,0,295));
    world.add(box1);

    // auto glass = std::make_shared<Dielectric>(1.5);
    world.add(std::make_shared<Sphere>(Point3(190,90,190), 90, glass));

    HittableList lights;
    auto m = std::shared_ptr<Material>();
    lights.add(std::make_shared<Quad>(Point3(343,554,332), Vec3(-130,0,0), Vec3(0,0,-105), m));
    //lights.add(std::make_shared<Sphere>(Point3(190, 90, 190), 90, m));

    //std::shared_ptr<Hittable> boxLight = box(Point3(0,0,0), Point3(165,330,165), m);
    //boxLight = std::make_shared<RotateY>(box1, 15);
    //boxLight = std::make_shared<Translate>(box1, Vec3(265,0,295));
    //lights.add(boxLight);

    Camera cam;

    cam.aspectRatio      = 1.0;
    cam.imageWidth       = 400;
    cam.samplesPerPixel  = 1000;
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
