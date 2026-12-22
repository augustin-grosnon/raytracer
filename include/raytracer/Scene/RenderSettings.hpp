#ifndef RAYTRACER_SCENE_RENDERSETTINGS_HPP
#define RAYTRACER_SCENE_RENDERSETTINGS_HPP

#include "raytracer/Image/Display.hpp"
#include "raytracer/Image/Extent.hpp"

namespace raytracer
{

struct RenderSettings
{
    Extent size{.width = 800, .height = 800};
    int samples = 256;
    int depth = 50;
    float noiseThreshold = 0;
    bool denoise = false;
    Display display;
};

} // namespace raytracer

#endif // RAYTRACER_SCENE_RENDERSETTINGS_HPP
