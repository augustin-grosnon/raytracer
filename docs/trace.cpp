#include "Main.hpp"

#include "Dielectric.hpp"
#include "DiffuseLight.hpp"
#include "Factory.hpp"
#include "HitRecord.hpp"
#include "HittablePdf.hpp"
#include "Isotropic.hpp"
#include "Lambertian.hpp"
#include "Math/Math.hpp"
#include "Metal.hpp"
#include "MixturePdf.hpp"
#include "Scene.hpp"
#include "ScatterRecord.hpp"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    struct View {
        double center[3];
        double u[3];
        double v[3];
        double w[3];
        double halfWidth;
        double halfHeight;
    };

    struct Bounce {
        std::string material;
        std::string branch;
        double x = -1;
        double y = -1;
        rtx::Color attenuation;
        rtx::Color emission;
        double pdf = 0;
        double scatteringPdf = 0;
        rtx::Color result;
    };

    double dot(const double *a, const double *b)
    {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    void normalize(double *a)
    {
        const double length = std::sqrt(dot(a, a));
        for (int k = 0; k < 3; ++k)
            a[k] /= length;
    }

    View makeView(const rtx::Camera &camera, double aspect)
    {
        View view{};
        const double from[3] = {camera._lookfrom.x(), camera._lookfrom.y(), camera._lookfrom.z()};
        const double at[3] = {camera._lookat.x(), camera._lookat.y(), camera._lookat.z()};
        const double up[3] = {camera._vup.x(), camera._vup.y(), camera._vup.z()};
        for (int k = 0; k < 3; ++k) {
            view.center[k] = from[k];
            view.w[k] = from[k] - at[k];
        }
        normalize(view.w);
        view.u[0] = up[1] * view.w[2] - up[2] * view.w[1];
        view.u[1] = up[2] * view.w[0] - up[0] * view.w[2];
        view.u[2] = up[0] * view.w[1] - up[1] * view.w[0];
        normalize(view.u);
        view.v[0] = view.w[1] * view.u[2] - view.w[2] * view.u[1];
        view.v[1] = view.w[2] * view.u[0] - view.w[0] * view.u[2];
        view.v[2] = view.w[0] * view.u[1] - view.w[1] * view.u[0];
        view.halfHeight = std::tan(camera._vfov * M_PI / 360.0);
        view.halfWidth = view.halfHeight * aspect;
        return view;
    }

    bool project(const View &view, const double *point, double &x, double &y)
    {
        double d[3];
        for (int k = 0; k < 3; ++k)
            d[k] = point[k] - view.center[k];
        const double depth = -dot(d, view.w);
        if (depth <= 1e-6)
            return false;
        x = (dot(d, view.u) / depth / view.halfWidth + 1) / 2;
        y = (1 - dot(d, view.v) / depth / view.halfHeight) / 2;
        return true;
    }

    std::string materialName(const rtx::Material *material)
    {
        if (dynamic_cast<const rtx::DiffuseLight *>(material))
            return "light";
        if (dynamic_cast<const rtx::Dielectric *>(material))
            return "glass";
        if (dynamic_cast<const rtx::Metal *>(material))
            return "metal";
        if (dynamic_cast<const rtx::Isotropic *>(material))
            return "volume";
        if (dynamic_cast<const rtx::Lambertian *>(material))
            return "diffuse";
        return "other";
    }

    rtx::Color trace(const View &view, const rtx::Ray &ray, int depth, const rtx::Hittable &world,
        const rtx::Hittable &lights, const rtx::Color &background, std::vector<Bounce> &path)
    {
        if (depth <= 0) {
            path.push_back({.material = "", .branch = "depth"});
            return rtx::Color(0, 0, 0);
        }

        rtx::HitRecord rec;
        if (!world.hit(ray, rtx::Interval(0.001, rtx::Math::_infinity), rec)) {
            Bounce miss{.material = "", .branch = "miss"};
            const rtx::Vec3 &d = ray.direction();
            const double far[3] = {ray.origin().x() + d.x() * 4000, ray.origin().y() + d.y() * 4000, ray.origin().z() + d.z() * 4000};
            project(view, far, miss.x, miss.y);
            miss.result = background;
            path.push_back(miss);
            return background;
        }

        const size_t index = path.size();
        path.push_back({.material = materialName(rec._mat.get())});
        const double point[3] = {rec._p.x(), rec._p.y(), rec._p.z()};
        project(view, point, path[index].x, path[index].y);

        rtx::ScatterRecord srec;
        const rtx::Color emission = rec._mat->emitted(ray, rec, rec._u, rec._v, rec._p);
        path[index].emission = emission;

        if (!rec._mat->scatter(ray, rec, srec)) {
            path[index].branch = "emit";
            path[index].result = emission;
            return emission;
        }
        path[index].attenuation = srec._attenuation;

        if (srec._skipPdf) {
            path[index].branch = "specular";
            const rtx::Color result = srec._attenuation * trace(view, srec._skipPdfRay, depth - 1, world, lights, background, path);
            path[index].result = result;
            return result;
        }

        auto lightPdf = rtx::Factory::createPdf<rtx::HittablePdf>(lights, rec._p);
        rtx::MixturePdf mixture(lightPdf, srec._pdfPtr);
        const rtx::Ray scattered(rec._p, mixture.generate(), ray.time());
        const double pdf = mixture.value(scattered.direction());
        const double scatteringPdf = rec._mat->scatteringPdf(ray, rec, scattered);
        path[index].branch = "mixture";
        path[index].pdf = pdf;
        path[index].scatteringPdf = scatteringPdf;

        const rtx::Color incoming = trace(view, scattered, depth - 1, world, lights, background, path);
        const rtx::Color result = emission + (srec._attenuation * scatteringPdf * incoming) / pdf;
        path[index].result = result;
        return result;
    }

    void writeColor(const rtx::Color &color)
    {
        std::printf("[%.4g,%.4g,%.4g]", color.r(), color.g(), color.b());
    }
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        std::cerr << "usage: trace <scene.cfg> <grid> <paths per pixel>" << std::endl;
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
    const int grid = std::stoi(argv[2]);
    const int paths = std::stoi(argv[3]);
    rtx::Camera &camera = scene.getCamera();
    const View view = makeView(camera, camera._aspectRatio);

    std::printf("{\"width\":%d,\"aspect\":%g,\"depth\":%d,\"samples\":%d,\"grid\":%d,\"pixels\":[", camera._imageWidth, camera._aspectRatio,
        camera._maxDepth, camera._samplesPerPixel, grid);
    for (int row = 0; row < grid; ++row) {
        for (int column = 0; column < grid; ++column) {
            const double x = (column + 0.5) / grid;
            const double y = (row + 0.5) / grid;
            const double target[3] = {
                view.center[0] - view.w[0] + view.u[0] * (2 * x - 1) * view.halfWidth - view.v[0] * (2 * y - 1) * view.halfHeight,
                view.center[1] - view.w[1] + view.u[1] * (2 * x - 1) * view.halfWidth - view.v[1] * (2 * y - 1) * view.halfHeight,
                view.center[2] - view.w[2] + view.u[2] * (2 * x - 1) * view.halfWidth - view.v[2] * (2 * y - 1) * view.halfHeight,
            };
            const rtx::Point3 origin(view.center[0], view.center[1], view.center[2]);
            const rtx::Vec3 direction(target[0] - view.center[0], target[1] - view.center[1], target[2] - view.center[2]);
            std::printf("%s[", row + column ? "," : "");
            for (int p = 0; p < paths; ++p) {
                std::vector<Bounce> path;
                const rtx::Color color = trace(view, rtx::Ray(origin, direction, rtx::Math::randomDouble()), camera._maxDepth,
                    scene.getWorld(), scene.getLights(), camera._background, path);
                std::printf("%s{\"color\":", p ? "," : "");
                writeColor(color);
                std::printf(",\"bounces\":[");
                for (size_t b = 0; b < path.size(); ++b) {
                    const Bounce &bounce = path[b];
                    std::printf("%s{\"m\":\"%s\",\"b\":\"%s\",\"x\":%.4f,\"y\":%.4f,\"a\":", b ? "," : "", bounce.material.c_str(),
                        bounce.branch.c_str(), bounce.x, bounce.y);
                    writeColor(bounce.attenuation);
                    std::printf(",\"e\":");
                    writeColor(bounce.emission);
                    std::printf(",\"p\":%.4g,\"s\":%.4g,\"r\":", bounce.pdf, bounce.scatteringPdf);
                    writeColor(bounce.result);
                    std::printf("}");
                }
                std::printf("]}");
            }
            std::printf("]");
        }
    }
    std::printf("]}\n");
    return 0;
}
