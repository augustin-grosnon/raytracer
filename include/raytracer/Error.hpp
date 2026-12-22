#ifndef RAYTRACER_ERROR_HPP
#define RAYTRACER_ERROR_HPP

#include <expected>
#include <string>

namespace raytracer
{

struct Error
{
    std::string message;
};

template <typename T> using Result = std::expected<T, Error>;

} // namespace raytracer

#endif // RAYTRACER_ERROR_HPP
