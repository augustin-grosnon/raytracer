#include "raytracer/Viewer/Fonts.hpp"

#include <span>

namespace raytracer
{

namespace
{

constexpr unsigned char regular[] = {
#embed "Inter-Regular.ttf"
};

constexpr unsigned char semiBold[] = {
#embed "Inter-SemiBold.ttf"
};

} // namespace

auto regularFont() -> std::span<const unsigned char>
{
    return regular;
}

auto semiBoldFont() -> std::span<const unsigned char>
{
    return semiBold;
}

} // namespace raytracer
