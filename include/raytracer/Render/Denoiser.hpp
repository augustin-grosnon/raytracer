#ifndef RAYTRACER_RENDER_DENOISER_HPP
#define RAYTRACER_RENDER_DENOISER_HPP

#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/Film.hpp"

namespace raytracer
{

[[nodiscard]] auto denoise(const Film& film) -> Image<Vec3>;

} // namespace raytracer

#endif // RAYTRACER_RENDER_DENOISER_HPP
