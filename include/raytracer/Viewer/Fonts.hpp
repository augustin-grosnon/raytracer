#ifndef RAYTRACER_VIEWER_FONTS_HPP
#define RAYTRACER_VIEWER_FONTS_HPP

#include <span>

namespace raytracer
{

[[nodiscard]] auto regularFont() -> std::span<const unsigned char>;

[[nodiscard]] auto semiBoldFont() -> std::span<const unsigned char>;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_FONTS_HPP
