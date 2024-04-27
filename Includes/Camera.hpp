/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Camera
*/

#ifndef CAMERA_HPP_
    #define CAMERA_HPP_
    #include "Math.hpp"
    #include "Hittable.hpp"
    #include "Material.hpp"

class Camera {
    public:
        double aspectRatio = 1.0f;
        int imageWidth = 100;
        int samplesPerPixel = 10;
        int maxDepth = 10;
        Color background;

        double vfov = 90;
        Point3 lookfrom = Point3(0, 0, 0);
        Point3 lookat = Point3(0, 0, -1);
        Vec3 vup = Vec3(0, 1, 0);

        double defocusAngle = 0;
        double focusDist = 10;

        float progress = 0.0f;

        void displayProgressBar()
        {
            static const int barWidth = 100;

            std::clog << "[";
            int pos = barWidth * progress;
            for (int i = 0; i < barWidth; i += 1) {
                if (i < pos)
                    std::clog << "=";
                if (i == pos)
                    std::clog << ">";
                if (i > pos)
                    std::clog << " ";
            }
            std::clog << "] " << int(progress * 100.0) << " %\r";
            std::clog.flush();
        }

        void render(const Hittable &world, const Hittable &lights) {
            initialize();

            std::cout << "P3\n" << imageWidth << ' ' << imageHeight << "\n255\n";

            const double total = imageHeight * imageWidth;
            for (size_t j = 0; j < imageHeight; ++j) {
                for (size_t i = 0; i < imageWidth; ++i) {
                    const int remaining = (imageHeight - j - 1) * imageWidth + (imageWidth - i);
                    progress = (total - remaining) / total;
                    displayProgressBar();
                    //std::clog << "\rPixels remaining: " << (imageHeight - j - 1) * imageWidth + (imageWidth - i) << " " << std::flush;

                    Color pixelColor(0, 0, 0);
                    for (int sJ = 0; sJ < sqrtSpp; sJ++) {
                        for (int sI = 0; sI < sqrtSpp; sI++) {
                            Ray r = getRay(i, j, sI, sJ);
                            pixelColor += rayColor(r, maxDepth, world, lights);
                        }
                    }
                    writeColor(std::cout, pixelSamplesScale * pixelColor);
                }
            }
            progress = 1.0f;
            displayProgressBar();
            std::clog << std::endl << "\rDone." << std::endl;
        }

    private:
        size_t imageHeight;
        double pixelSamplesScale;
        int sqrtSpp;
        double recipSqrtSpp;
        Point3 center;
        Point3 pixel00Loc;
        Vec3 pixelDeltaU;
        Vec3 pixelDeltaV;
        Vec3 u;
        Vec3 v;
        Vec3 w;
        Vec3 defocusDiskU;
        Vec3 defocusDiskV;

        void initialize() {
            imageHeight = size_t(imageWidth / aspectRatio);
            imageHeight = (imageHeight < 1) ? 1 : imageHeight;

            sqrtSpp = int(sqrt(samplesPerPixel));
            pixelSamplesScale = 1.0 / (sqrtSpp * sqrtSpp);
            recipSqrtSpp = 1.0 / sqrtSpp;

            pixelSamplesScale = 1.0 / samplesPerPixel;

            center = lookfrom;

            auto theta = Math::degreesToRadians(vfov);
            auto h = tan(theta/2);
            auto viewportHeight = 2 * h * focusDist;
            auto viewportWidth = viewportHeight * (double(imageWidth) / imageHeight);

            w = unitVector(lookfrom - lookat);
            u = unitVector(cross(vup, w));
            v = cross(w, u);

            Vec3 viewportU = viewportWidth * u;
            Vec3 viewportV = viewportHeight * -v;

            pixelDeltaU = viewportU / imageWidth;
            pixelDeltaV = viewportV / imageHeight;

            auto viewportUpperLeft = center - (focusDist * w) - viewportU / 2 - viewportV / 2;
            pixel00Loc = viewportUpperLeft + 0.5 * (pixelDeltaU + pixelDeltaV);

            auto defocusRadius = focusDist * tan(Math::degreesToRadians(defocusAngle / 2));
            defocusDiskU = u * defocusRadius;
            defocusDiskV = v * defocusRadius;
        }

        Ray getRay(int i, int j, int sI, int sJ) const {
            auto offset = sampleSquareStratified(sI, sJ);
            auto pixelSample = pixel00Loc
                            + ((i + offset.x()) * pixelDeltaU)
                            + ((j + offset.y()) * pixelDeltaV);

            auto rayOrigin = (defocusAngle <= 0) ? center : defocusDiskSample();
            auto rayDirection = pixelSample - rayOrigin;
            auto rayTime = Math::randomDouble();

            return Ray(rayOrigin, rayDirection, rayTime);
        }

        Vec3 sampleSquareStratified(int sI, int sJ) const {
            auto px = ((sI + Math::randomDouble()) * recipSqrtSpp) - 0.5;
            auto py = ((sJ + Math::randomDouble()) * recipSqrtSpp) - 0.5;

            return Vec3(px, py, 0);
        }

        Vec3 sampleSquare() const {
            return Vec3(Math::randomDouble() - 0.5, Math::randomDouble() - 0.5, 0);
        }

        Vec3 sampleDisk(double radius) const {
            return radius * randomInUnitDisk();
        }

        Point3 defocusDiskSample() const {
            auto p = randomInUnitDisk();
            return center + (p[0] * defocusDiskU) + (p[1] * defocusDiskV);
        }

        Color rayColor(const Ray &r, int depth, const Hittable &world, const Hittable &lights) const {
            if (depth <= 0)
                return Color(0, 0, 0);

            HitRecord rec;

            if (!world.hit(r, Interval(0.001, Math::infinity), rec))
                return background;

            ScatterRecord srec;
            Color colorFromEmission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

            if (!rec.mat->scatter(r, rec, srec))
                return colorFromEmission;

            if (srec.skipPdf) {
                return srec.attenuation * rayColor(srec.skipPdfRay, depth-1, world, lights);
            }

            auto lightPtr = std::make_shared<HittablePdf>(lights, rec.p);
            MixturePdf p(lightPtr, srec.pdfPtr);

            Ray scattered = Ray(rec.p, p.generate(), r.time());
            auto pdfVal = p.value(scattered.direction());

            double scatteringPdf = rec.mat->scatteringPdf(r, rec, scattered);

            Color sampleColor = rayColor(scattered, depth-1, world, lights);
            Color colorFromScatter = (srec.attenuation * scatteringPdf * sampleColor) / pdfVal;

            return colorFromEmission + colorFromScatter;
        }
};

#endif /* !CAMERA_HPP_ */
