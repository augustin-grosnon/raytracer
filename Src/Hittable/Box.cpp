/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Box.cpp
*/

#include "../../Includes/Box.hpp"
#include "../../Includes/Quad.hpp"
#include "../../Includes/Vec3.hpp"
#include "../../Includes/Point3.hpp"
#include "../../Includes/Math/Matrix/Matrix.hpp"
#include <memory>
#include <cmath>

namespace rtx
{
    Box::Box(const Point3 &a, const Point3 &b, std::shared_ptr<Material> mat)
        : _a(a), _b(b), _mat(mat) {
        Point3 min(fmin(a.x(), b.x()), fmin(a.y(), b.y()), fmin(a.z(), b.z()));
        Point3 max(fmax(a.x(), b.x()), fmax(a.y(), b.y()), fmax(a.z(), b.z()));

        Vec3 dx(max.x() - min.x(), 0, 0);
        Vec3 dy(0, max.y() - min.y(), 0);
        Vec3 dz(0, 0, max.z() - min.z());

        _objects.push_back(std::make_shared<Quad>(Point3(min.x(), min.y(), max.z()),  dx,  dy, mat)); // front
        _objects.push_back(std::make_shared<Quad>(Point3(max.x(), min.y(), max.z()), -dz,  dy, mat)); // right
        _objects.push_back(std::make_shared<Quad>(Point3(max.x(), min.y(), min.z()), -dx,  dy, mat)); // back
        _objects.push_back(std::make_shared<Quad>(Point3(min.x(), min.y(), min.z()),  dz,  dy, mat)); // left
        _objects.push_back(std::make_shared<Quad>(Point3(min.x(), max.y(), max.z()),  dx, -dz, mat)); // top
        _objects.push_back(std::make_shared<Quad>(Point3(min.x(), min.y(), min.z()),  dx,  dz, mat)); // bottom
    }

    Box::~Box() {}

    std::shared_ptr<Hittable> Box::applyTransformation(const Matrix &matrix)
    {
        switch (matrix.getType()) {
            case Matrix::Type::Translation: {
                _a = _a * matrix;
                _b = _b * matrix;
                break;
            }
            case Matrix::Type::RotationX:
            case Matrix::Type::RotationY:
            case Matrix::Type::RotationZ: {
                _a = _a * matrix;
                _b = _b * matrix;
                break;
            }
            case Matrix::Type::Scale:
                _b = _b * matrix;
                break;
            case Matrix::Type::ShearX:
            case Matrix::Type::ShearY:
            case Matrix::Type::ShearZ:
                break;
        }
        std::shared_ptr<Hittable> quad = std::make_shared<Box>(_a, _b, _mat);

        return quad;
    }
};
