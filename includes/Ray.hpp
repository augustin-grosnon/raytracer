/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Ray.hpp
*/

#ifndef BOOTSTRAP_RAYTRACER_RAY_HPP
    #define BOOTSTRAP_RAYTRACER_RAY_HPP
    #include "../includes/Vector3D.hpp"
    #include "../includes/Point3D.hpp"

namespace RayTracer {
    class Ray {
    public:
        Ray();
        Ray(Math::Point3D origin, Math::Vector3D direction);
        ~Ray();

        const Math::Point3D &getOrigin() const { return _origin; }
        const Math::Vector3D &getDirection() const { return _direction; }

        Math::Point3D at(double t) const;

    private:
        Math::Point3D _origin;
        Math::Vector3D _direction;
    };
}

#endif //BOOTSTRAP_RAYTRACER_RAY_HPP
