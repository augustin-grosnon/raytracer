/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Camera
*/

#include "Camera.hpp"
#include "ScatterRecord.hpp"
#include "HittablePdf.hpp"
#include "MixturePdf.hpp"
#include "Scene.hpp"

namespace rtx
{
    using DisplayFunction = void (Camera::*)(const Hittable &, const Hittable &);

    void Camera::render(const Hittable &world, const Hittable &lights)
    {
        initialize();

        baseLookfrom = lookfrom;
        baseLookat = lookat;
        baseVup = vup;

        DisplayFunction displayFunc = nullptr;

        if (sfmlDisplay == "moving")
            displayFunc = &Camera::handleMoving;
        else if (sfmlDisplay == "on")
            displayFunc = &Camera::handleSfmlDisplay;
        else
            displayFunc = &Camera::renderToPPM;

        if (displayFunc)
            (this->*displayFunc)(world, lights);
        else
            std::cerr << "Unknown display mode: " << sfmlDisplay << std::endl;
    }

    void Camera::renderToPPM(const Hittable &world, const Hittable &lights)
    {
        std::cout << "P3\n" << imageWidth << ' ' << imageHeight << "\n255\n";

        const size_t numThreads = std::thread::hardware_concurrency();
        std::vector<std::thread> threads(numThreads);
        std::atomic<size_t> row(0);
        std::atomic<size_t> pixelsProcessed(0);
        std::vector<std::vector<Color>> threadPixelBuffer(numThreads, std::vector<Color>(imageWidth * imageHeight));

        auto renderRow = [&](size_t threadIndex) {
            while (true) {
                size_t j = row.fetch_add(1, std::memory_order_relaxed);
                if (j >= imageHeight)
                    break;

                for (size_t i = 0; i < imageWidth; ++i) {
                    threadPixelBuffer[threadIndex][j * imageWidth + i] = renderPixel(i, j, world, lights, samplesPerPixel);
                    pixelsProcessed.fetch_add(1, std::memory_order_relaxed);
                }

                if (j % 10 == 0)
                    displayProgressBar(pixelsProcessed);
            }
        };

        for (size_t t = 0; t < numThreads; ++t)
            threads[t] = std::thread(renderRow, t);

        for (auto &thread : threads)
            if (thread.joinable())
                thread.join();

        displayProgressBar(pixelsProcessed);

        std::vector<Color> combinedPixelBuffer(imageWidth * imageHeight);
        for (size_t t = 0; t < numThreads; ++t)
            for (size_t i = 0; i < imageWidth * imageHeight; ++i)
                combinedPixelBuffer[i] += threadPixelBuffer[t][i];

        switch (lowResFilterOn) {
            case true:
                displayLowRes(combinedPixelBuffer);
                break;
            default:
                display(combinedPixelBuffer);
                break;
        }

        std::clog << std::endl << "Done." << std::endl;
    }

    Color Camera::renderPixel(int i, int j, const Hittable &world, const Hittable &lights, int spp, bool checkSuperSampling)
    {
        Color pixelColor(0, 0, 0);

        std::pair<int, double> samples(spp, 1.0 / spp);
        if (checkSuperSampling && adaptativeSupersamplingOn)
            samples = determineSampleCount(world, lights, i, j);
        int sqrtSam = int(sqrt(samples.first));

        for (int sJ = 0; sJ < sqrtSam; ++sJ) {
            for (int sI = 0; sI < sqrtSam; ++sI) {
                Ray r = getRay(i, j, sI, sJ);
                pixelColor += rayColor(r, maxDepth, world, lights);
            }
        }

        return pixelColor * samples.second;
    }

    std::unique_ptr<std::vector<sf::Uint8>> Camera::renderSfmlPreview(const Hittable &world, const Hittable &lights, bool lowRes)
    {
        // ? denoise -> remove antialiasing for fast render

        std::unique_ptr<std::vector<sf::Uint8>> pixels = std::make_unique<std::vector<sf::Uint8>>(imageWidth * imageHeight * 4);

        const size_t numThreads = std::thread::hardware_concurrency();
        std::vector<std::thread> threads(numThreads);
        std::atomic<size_t> row(0);
        std::atomic<size_t> pixelsProcessed(0);

        auto renderRow = [&](size_t threadIndex) {
            while (true) {
                size_t j = row.fetch_add(1, std::memory_order_relaxed);
                if (j >= imageHeight)
                    break;

                for (size_t i = 0; i < imageWidth; ++i) {
                    size_t pixelIndex = (j * imageWidth + i) * 4;
                    Color pixelColor = renderPixel(i, j, world, lights, lowRes ? 1 :samplesPerPixel, !lowRes);
                    setColorToPixels(pixelColor, pixelIndex, *pixels);
                    pixelsProcessed.fetch_add(1, std::memory_order_relaxed);
                }
            }
        };

        for (size_t t = 0; t < numThreads; ++t)
            threads[t] = std::thread(renderRow, t);

        for (auto &thread : threads)
            if (thread.joinable())
                thread.join();

        return pixels;
    }

    void Camera::handleSfmlDisplay(const Hittable &world, const Hittable &lights)
    {
        unsigned int numThreads = std::thread::hardware_concurrency();

        sf::RenderWindow window(sf::VideoMode(1920, 1080), "Ray tracer");

        double scaleX = 1920.0 / imageWidth;
        double scaleY = 1080.0 / imageHeight;
        double scaleFactor = std::min(scaleX, scaleY);

        size_t scaledWidth = static_cast<size_t>(imageWidth * scaleFactor);
        size_t scaledHeight = static_cast<size_t>(imageHeight * scaleFactor);

        int posX = (1920 - scaledWidth) / 2;
        int posY = (1080 - scaledHeight) / 2;

        sf::Sprite sprite;
        sprite.setPosition(posX, posY);

        std::unique_ptr<std::vector<sf::Uint8>> pixels = renderSfmlPreview(world, lights, true);

        sf::Texture texture;
        texture.create(imageWidth, imageHeight);
        sprite.setTexture(texture);
        sprite.setScale(scaleFactor, scaleFactor);

        std::atomic<size_t> nextPixelIndex(0);
        std::vector<std::thread> threads = std::vector<std::thread>(numThreads);

        threadsRunning = true;

        auto renderPixels = [&](size_t threadId) {
            while (threadsRunning) {
                size_t i = nextPixelIndex.fetch_add(1);
                if (i >= imageWidth * imageHeight)
                    break;

                size_t j = i / imageWidth;
                size_t pixelIndex = (j * imageWidth + i % imageWidth) * 4;

                setColorToPixels(renderPixel(i % imageWidth, j, world, lights, samplesPerPixel), pixelIndex, *pixels);
            }
        };

        for (size_t t = 0; t < numThreads; ++t)
            threads[t] = std::thread(renderPixels, t);

        while (window.isOpen()) {
            sf::Event event;

            while (window.pollEvent(event)) {
                if (event.type == sf::Event::Closed) {
                    threadsRunning = false;
                    window.close();
                    saveImageToFile(*pixels);
                }
                if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Key::R) {
                    for (auto &thread : threads)
                        if (thread.joinable())
                            thread.join();

                    if (!Scene::getInstance().parse()) {
                        std::cerr << "no lights in updated config file" << std::endl;
                        window.close();
                        break;
                    }

                    nextPixelIndex = 0;
                    threadsRunning = true;

                    for (size_t t = 0; t < numThreads; ++t)
                        threads[t] = std::thread(renderPixels, t);
                }
            }

            texture.update(pixels->data());
            window.clear(sf::Color::Black);
            window.draw(sprite);
            window.display();
        }

        for (auto &thread : threads)
            if (thread.joinable())
                thread.join();
    }

    void Camera::setColorToPixels(const Color& color, size_t pixelIndex, std::vector<sf::Uint8> &pixels)
    {
        double r = color.r();
        double g = color.g();
        double b = color.b();

        if (r != r)
            r = 0.0;
        if (g != g)
            g = 0.0;
        if (b != b)
            b = 0.0;

        r = Color::linearToGamma(r);
        g = Color::linearToGamma(g);
        b = Color::linearToGamma(b);

        static const Interval intensity(0.0, 0.999);
        int rbyte = static_cast<int>(256 * intensity.clamp(r));
        int gbyte = static_cast<int>(256 * intensity.clamp(g));
        int bbyte = static_cast<int>(256 * intensity.clamp(b));

        pixels[pixelIndex] = static_cast<sf::Uint8>(rbyte);
        pixels[pixelIndex + 1] = static_cast<sf::Uint8>(gbyte);
        pixels[pixelIndex + 2] = static_cast<sf::Uint8>(bbyte);
        pixels[pixelIndex + 3] = 255;
    }

    void Camera::handleMoving(const Hittable &world, const Hittable &lights)
    {
        sf::RenderWindow window(sf::VideoMode(1920, 1080), "Ray tracer");

        window.setFramerateLimit(60);

        double scaleX = 1920.0 / imageWidth;
        double scaleY = 1080.0 / imageHeight;
        double scaleFactor = std::min(scaleX, scaleY);

        size_t scaledWidth = static_cast<size_t>(imageWidth * scaleFactor);
        size_t scaledHeight = static_cast<size_t>(imageHeight * scaleFactor);
        int posX = (1920 - scaledWidth) / 2;
        int posY = (1080 - scaledHeight) / 2;

        sf::Sprite sprite;
        sprite.setPosition(posX, posY);

        std::unique_ptr<std::vector<sf::Uint8>> pixels = renderSfmlPreview(world, lights);

        sf::Texture texture;
        texture.create(imageWidth, imageHeight);
        texture.update(pixels->data());
        sprite.setTexture(texture);
        sprite.setScale(scaleFactor, scaleFactor);

        // sf::Clock clock;

        while (window.isOpen()) {
            sf::Event event;
            while (window.pollEvent(event)) {
                if (event.type == sf::Event::Closed) {
                    window.close();
                    saveImageToFile(*pixels);
                }
                if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Key::Tab) {

                    Point3 savedLookfrom = lookfrom;
                    Point3 savedLookat = lookat;
                    Vec3 savedVup = vup;

                    if (!Scene::getInstance().parse()) {
                        std::cerr << "no lights in updated config file" << std::endl;
                        window.close();
                        break;
                    }

                    lookfrom = savedLookfrom;
                    lookat = savedLookat;
                    vup = savedVup;

                    alreadyRotated = false;
                    moved = true;
                }
            }

            if (window.hasFocus()) {
                handleMoveKeyEvents();
                handleRotateKeyEvents();
            }

            initialize();

            if (moved) {
                pixels = renderSfmlPreview(world, lights);
                texture.update(pixels->data());
                moved = false;
            }

            window.clear(sf::Color::Black);
            window.draw(sprite);
            window.display();

            // sf::Time elapsed = clock.restart();
            // float fps = 1.f / elapsed.asSeconds();
            // std::cout << "FPS: " << fps << std::endl;
        }
    }

    void Camera::handleMoveKeyEvents()
    {
        double moveSpeed = 0.08;

        if (sf::Keyboard::isKeyPressed(sfmlKeys[0]))
            moveInDirection(lookat - lookfrom, moveSpeed);
        if (sf::Keyboard::isKeyPressed(sfmlKeys[1]))
            moveInDirection(lookfrom - lookat, moveSpeed / 2);
        if (sf::Keyboard::isKeyPressed(sfmlKeys[2]))
            moveSideways(-moveSpeed);
        if (sf::Keyboard::isKeyPressed(sfmlKeys[3]))
            moveSideways(moveSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Space))
            moveVertically(moveSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::LControl))
            moveVertically(-moveSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Escape)) {
            lookfrom = baseLookfrom;
            lookat = baseLookat;
            vup = baseVup;
            alreadyRotated = false;
            moved = true;
        }
    }

    void Camera::handleRotateKeyEvents()
    {
        double rotateSpeed = 2.0;

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Down))
            rotateViewVertically(lookat - lookfrom, -rotateSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Up))
            rotateViewVertically(lookat - lookfrom, rotateSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Right))
            rotateViewHorizontally(vup, -rotateSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Left))
            rotateViewHorizontally(vup, rotateSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::R))
            barrelRoll(lookfrom - lookat , rotateSpeed);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::L))
            barrelRoll(lookat - lookfrom, rotateSpeed);
    }

    void Camera::moveInDirection(const Vec3 &direction, double speed)
    {
        lookfrom += speed * std::max(alreadyRotated * 1000, 1) * direction;
        lookat += speed * std::max(alreadyRotated * 1000, 1) * direction;
        moved = true;
    }

    void Camera::moveSideways(double speed)
    {
        Vec3 right = Vec3::cross(lookat - lookfrom, vup);
        lookfrom += speed / 4 * std::max(alreadyRotated * 1000, 1) * right;
        lookat += speed / 4 * std::max(alreadyRotated * 1000, 1) * right;
        moved = true;
    }

    void Camera::moveVertically(double speed)
    {
        Vec3 up = Vec3::unitVector(vup);
        lookfrom += speed / 4 * 1000 * up;
        lookat += speed / 4 * 1000 * up;
        moved = true;
    }

    void Camera::rotateViewVertically(const Vec3 &axis, double angle)
    {
        alreadyRotated = true;
        Vec3 viewDir = Point3::unitVector(axis);
        Vec3 newDir = viewDir.rotate(angle, Vec3::cross(viewDir, vup));
        lookat = lookfrom + newDir;
        moved = true;
    }

    void Camera::rotateViewHorizontally(const Vec3 &axis, double angle)
    {
        alreadyRotated = true;
        Vec3 viewDir = Point3::unitVector(lookat - lookfrom);
        Vec3 newDir = viewDir.rotate(angle, Vec3::unitVector(axis));
        lookat = lookfrom + newDir;
        moved = true;
    }

    void Camera::barrelRoll(const Vec3 &axis, double angle)
    {
        Vec3 newVup = vup.rotate(angle, Vec3::unitVector(axis));
        vup = Point3::unitVector(newVup);
        lookat = lookfrom + Vec3(lookat - lookfrom).rotate(angle, Vec3::unitVector(axis));
        moved = true;
    }

    void Camera::saveImageToFile(const std::vector<sf::Uint8> &pixels)
    {
        sf::Image image;
        image.create(imageWidth, imageHeight, pixels.data());

        if (image.saveToFile("image.png"))
            std::cout << "Image saved to file: image.png" << std::endl;
        else
            std::cerr << "Failed to save image to file" << std::endl;
    }

    void Camera::display(const std::vector<rtx::Color> &combinedPixelBuffer) const
    {
        for (size_t j = 0; j < imageHeight; ++j) {
            for (size_t i = 0; i < imageWidth; ++i) {
                const Color &pixelColor = combinedPixelBuffer[j * imageWidth + i];
                Color::writeColor(std::cout, pixelColor);
            }
        }
    }

    void Camera::displayLowRes(const std::vector<rtx::Color> &combinedPixelBuffer) const
    {
        std::vector<Color> smoothedPixelBuffer(imageWidth * imageHeight);

        double threshold = lowResThreshold;

        for (size_t j = 0; j < imageHeight; ++j) {
            for (size_t i = 0; i < imageWidth; ++i) {
                Color centerColor = combinedPixelBuffer[j * imageWidth + i];
                Color sumColor(0, 0, 0);
                int numNeighbors = 0;

                for (int dj = -1; dj <= 1; ++dj) {
                    for (int di = -1; di <= 1; ++di) {
                        int ni = i + di;
                        int nj = j + dj;
                        if (ni >= 0 && ni < imageWidth && nj >= 0 && nj < imageHeight) {
                            sumColor += combinedPixelBuffer[nj * imageWidth + ni];
                            numNeighbors++;
                        }
                    }
                }

                Color smoothedColor = sumColor / numNeighbors;
                double diff = colorDistance(centerColor, smoothedColor);

                if (diff > threshold) {
                    smoothedPixelBuffer[j * imageWidth + i] = smoothedColor;
                } else {
                    smoothedPixelBuffer[j * imageWidth + i] = centerColor;
                }
            }
        }

        for (size_t j = 0; j < imageHeight; ++j) {
            for (size_t i = 0; i < imageWidth; ++i) {
                const Color &pixelColor = smoothedPixelBuffer[j * imageWidth + i];
                Color::writeColor(std::cout, pixelColor);
            }
        }
    }

    double Camera::colorDistance(const Color& c1, const Color& c2) const
    {
        double dr = c1.r() - c2.r();
        double dg = c1.g() - c2.g();
        double db = c1.b() - c2.b();
        return std::sqrt(dr * dr + dg * dg + db * db);
    }

    std::pair<int, double> Camera::determineSampleCount(const Hittable &world, const Hittable &lights, size_t i, size_t j) const
    {
        const double threshold = adaptativeSupersamplingThreshold;

        Color centerColor = rayColor(getRay(i, j), maxDepth, world, lights);
        double pixelContrast = 0.0;
        for (int di = -1; di <= 1; ++di) {
            for (int dj = -1; dj <= 1; ++dj) {
                if (i + di >= 0 && i + di < imageWidth && j + dj >= 0 && j + dj < imageHeight) {
                    Color neighborColor = rayColor(getRay(i + di, j + dj), maxDepth, world, lights);
                    pixelContrast += colorDistance(centerColor, neighborColor);
                }
            }
        }

        int reducedSampleCount = 8;
        int reducedSampleTotal = std::max(samplesPerPixel / reducedSampleCount, 1);
        double reducedScale = 1.0 / reducedSampleTotal;

        return (pixelContrast <= threshold) ?
            std::pair<int, double>(reducedSampleTotal, reducedScale)
            : std::pair<int, double>(samplesPerPixel, pixelSamplesScale);
    }

    void Camera::initialize()
    {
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

        w = Vec3::unitVector(lookfrom - lookat);
        u = Vec3::unitVector(Vec3::cross(vup, w));
        v = Vec3::cross(w, u);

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

    Ray Camera::getRay(int i, int j, int sI, int sJ) const
    {
        auto offset = sampleSquareStratified(sI, sJ);
        auto pixelSample = pixel00Loc
                        + ((i + offset.x()) * pixelDeltaU)
                        + ((j + offset.y()) * pixelDeltaV);

        auto rayOrigin = (defocusAngle <= 0) ? center : defocusDiskSample();
        auto rayDirection = pixelSample - rayOrigin;
        auto rayTime = Math::randomDouble();

        return Ray(rayOrigin, rayDirection, rayTime);
    }

    Ray Camera::getRay(int i, int j) const
    {
        auto pixelSample = pixel00Loc + i * pixelDeltaU + j * pixelDeltaV;

        auto rayOrigin = (defocusAngle <= 0) ? center : defocusDiskSample();
        auto rayDirection = pixelSample - rayOrigin;
        auto rayTime = Math::randomDouble();

        return Ray(rayOrigin, rayDirection, rayTime);
    }

    Vec3 Camera::sampleSquareStratified(int sI, int sJ) const
    {
        auto px = ((sI + Math::randomDouble()) * recipSqrtSpp) - 0.5;
        auto py = ((sJ + Math::randomDouble()) * recipSqrtSpp) - 0.5;

        return Vec3(px, py, 0);
    }

    Vec3 Camera::sampleSquare() const
    {
        return Vec3(Math::randomDouble() - 0.5, Math::randomDouble() - 0.5, 0);
    }

    Vec3 Camera::sampleDisk(double radius) const
    {
        return radius * Vec3::randomInUnitDisk();
    }

    Point3 Camera::defocusDiskSample() const
    {
        auto p = Vec3::randomInUnitDisk();
        return center + (p[0] * defocusDiskU) + (p[1] * defocusDiskV);
    }

    Color Camera::rayColor(const Ray &r, int depth, const Hittable &world, const Hittable &lights) const
    {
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
            return srec.attenuation * rayColor(srec.skipPdfRay, depth - 1, world, lights);
        }

        auto lightPtr = std::make_shared<HittablePdf>(lights, rec.p);
        MixturePdf p(lightPtr, srec.pdfPtr);

        Ray scattered = Ray(rec.p, p.generate(), r.time());
        auto pdfVal = p.value(scattered.direction());

        double scatteringPdf = rec.mat->scatteringPdf(r, rec, scattered);

        Color sampleColor = rayColor(scattered, depth - 1, world, lights);
        Color colorFromScatter = (srec.attenuation * scatteringPdf * sampleColor) / pdfVal;

        return colorFromEmission + colorFromScatter;
    }

    void Camera::displayProgressBar(std::atomic_ulong &pixelsProcessed)
    {
        double progress = static_cast<double>(pixelsProcessed.load(std::memory_order_relaxed)) / (imageWidth * imageHeight) * 100;
        int barWidth = 100;
        std::stringstream progressBar;
        progressBar << "\rProgress: [";
        int pos = barWidth * progress / 100;
        for (int i = 0; i < barWidth; ++i) {
            if (i < pos)
                progressBar << "=";
            else if (i == pos)
                progressBar << ">";
            else
                progressBar << " ";
        }
        progressBar << "] " << std::fixed << std::setprecision(2) << progress << "%    " << std::flush;
        std::clog << progressBar.str();
    }
};
