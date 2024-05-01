/*
** EPITECH PROJECT, 2024
** raytracerPreparations++
** File description:
** test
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

void finalScene(int image_width, int samples_per_Math::pixel, int max_depth)
{
    // ! ground start
    HittableList boxes1;
    auto ground = std::make_shared<Lambertian>(Color(0.48, 0.83, 0.53));

    int boxes_per_side = 20;
    for (int i = 0; i < boxes_per_side; i++) {
        for (int j = 0; j < boxes_per_side; j++) {
            auto w = 100.0;
            auto x0 = -1000.0 + i*w;
            auto z0 = -1000.0 + j*w;
            auto y0 = 0.0;
            auto x1 = x0 + w;
            auto y1 = randomDouble(1,101);
            auto z1 = z0 + w;

            boxes1.add(Quad::box(Point3(x0,y0,z0), Point3(x1,y1,z1), ground));
        }
    }
    // ? ground end

    HittableList world;

    world.add(std::make_shared<BvhNode>(boxes1));

    // ! lamp start
    auto light = std::make_shared<DiffuseLight>(Color(7, 7, 7));
    world.add(std::make_shared<Quad>(Point3(123,554,147), Vec3(300,0,0), Vec3(0,0,265), light));
    // ? lamp end

    // ! moving lamb start
    // auto center1 = Point3(400, 400, 200);
    // auto center2 = center1 + Vec3(30,0,0);
    // auto sphere_material = std::make_shared<Lambertian>(Color(0.7, 0.3, 0.1));
    // world.add(std::make_shared<Sphere>(center1, center2, 50, sphere_material));
    // ? moving lamb end

    // ! glass start
    world.add(std::make_shared<Sphere>(Point3(260, 100, 45), 50, std::make_shared<Dielectric>(1.5)));
    world.add(std::make_shared<Sphere>(Point3(160, 150, 60), 50, std::make_shared<Dielectric>(1.5)));
    world.add(std::make_shared<Sphere>(Point3(88, 200, 90), 50, std::make_shared<Dielectric>(1.5)));
    // ? glass end

    // ! right metal ball start
    // world.add(std::make_shared<Sphere>(
    //     Point3(0, 150, 145), 50, std::make_shared<Metal>(Color(0.8, 0.8, 0.9), 1.0)
    // ));
    // ? right metal ball end

    // ! bowling ball start
    auto boundary = std::make_shared<Sphere>(Point3(360,150,145), 70, std::make_shared<Dielectric>(1.5));
    // world.add(boundary);
    // world.add(std::make_shared<ConstantMedium>(boundary, 0.2, Color(0.2, 0.4, 0.9)));
    boundary = std::make_shared<Sphere>(Point3(0,0,0), 5000, std::make_shared<Dielectric>(10.5));
    // world.add(std::make_shared<ConstantMedium>(boundary, .0001, Color(1,1,1)));
    world.add(boundary);
    // ! bowling ball end

    // ! planet start
    // auto emat = std::make_shared<Lambertian>(std::make_shared<ImageTexture>("earthmap.jpg"));
    // world.add(std::make_shared<Sphere>(Point3(400,200,400), 100, emat));
    // ? planet end

    // ! perlin start
    // auto pertext = std::make_shared<NoiseTexture>(0.2);
    // world.add(std::make_shared<Sphere>(Point3(220,280,300), 80, std::make_shared<Lambertian>(pertext)));
    // ? perlin end

    // ! bubbles start
    // HittableList boxes2;
    // auto white = std::make_shared<Lambertian>(Color(.73, .73, .73));
    // int ns = 1000;
    // for (int j = 0; j < ns; j++) {
    //     boxes2.add(std::make_shared<Sphere>(Point3::random(0,165), 10, white));
    // }

    // world.add(std::make_shared<Translate>(
    //     std::make_shared<RotateY>(
    //         std::make_shared<BvhNode>(boxes2), 15),
    //         Vec3(-100,270,395)
    //     )
    // );
    // ? bubbles end

    Camera cam;

    cam.aspectRatio      = 1.0;
    cam.imageWidth       = image_width;
    cam.samplesPerPixel = samples_per_Math::pixel;
    cam.maxDepth         = max_depth;
    cam.background        = Color(0,0,0);

    cam.vfov     = 40;
    cam.lookfrom = Point3(478, 278, -600);
    cam.lookat   = Point3(278, 278, 0);
    cam.vup      = Vec3(0,1,0);

    cam.defocusAngle = 0;

    cam.render(world);
}

int main(void)
{
    finalScene(200, 1000, 40);
    return 0;
}
