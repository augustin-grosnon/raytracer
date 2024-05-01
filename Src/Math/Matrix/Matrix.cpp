/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** matrix.cpp
*/

#include "../../../Includes/Math/Matrix/Matrix.hpp"
#include "Vec3.hpp"
#include <cmath>

namespace raytracer
{
    Matrix::Matrix() {}

    Matrix::~Matrix() {}

    void Matrix::clear()
    {
        for (size_t i = 0; i < 4; i += 1)
            for (size_t j = 0; j < 4; j += 1)
                data[i][j] = 0;
    }

    // https://en.wikipedia.org/wiki/Identity_matrix (first paragraph)
    void Matrix::applyIdentity()
    {
        clear();
        for (size_t i = 0; i < 4; i += 1)
            data[i][i] = 1.0f;
    }

    // https://wikimedia.org/api/rest_v1/media/math/render/svg/f8291f8c9e148126f931b49fa4fa9a96827aceeb
    // Cf. https://en.wikipedia.org/wiki/Translation_(geometry)
    void Matrix::applyTranslation(const Vec3 &v)
    {
        applyIdentity();
        data[3][0] = v.x();
        data[3][1] = v.y();
        data[3][2] = v.z();
    }

    // https://wikimedia.org/api/rest_v1/media/math/render/svg/a6821937d5031de282a190f75312353c970aa2df
    // Cf. https://en.wikipedia.org/wiki/Rotation_matrix
    void Matrix::applyRotationX(const float angle)
    {
        data[0][0] = 1.0f;
        data[1][1] = cosf(angle);
        data[1][2] = sinf(angle);
        data[2][1] = -sinf(angle);
        data[2][2] = cosf(angle);
        data[3][3] = 1.0f;
    }

    void Matrix::applyRotationY(const float angle)
    {
        data[0][0] = cosf(angle);
        data[2][0] = sinf(angle);
        data[1][1] = 1.0f;
        data[0][2] = -sinf(angle);
        data[2][2] = cosf(angle);
        data[3][3] = 1.0f;
    }

    void Matrix::applyRotationZ(const float angle)
    {
        data[0][0] = cosf(angle);
        data[1][0] = -sinf(angle);
        data[0][1] = sinf(angle);
        data[1][1] = cosf(angle);
        data[2][2] = 1.0f;
        data[3][3] = 1.0f;
    }

    // https://wikimedia.org/api/rest_v1/media/math/render/svg/4d4561ec79e4ad2fb898cf7b2f4ec0873a01fb31
    // Cf. https://en.wikipedia.org/wiki/Scaling_(geometry)#Matrix
    void Matrix::applyScale(const Vec3 &v)
    {
        applyIdentity();
        data[0][0] = v.x();
        data[1][1] = v.y();
        data[2][2] = v.z();
    }

    // https://www.geeksforgeeks.org/computer-graphics-3d-shearing-transformation/
    void Matrix::applyShearX(const float y, const float z)
    {
        applyIdentity();
        data[0][1] = y;
        data[0][2] = z;
    }

    void Matrix::applyShearY(const float x, const float z)
    {
        applyIdentity();
        data[1][0] = x;
        data[1][2] = z;
    }

    void Matrix::applyShearZ(const float x, const float y)
    {
        applyIdentity();
        data[2][0] = x;
        data[2][1] = y;
    }

    // https://www.geeksforgeeks.org/computer-graphics-reflection-transformation-in-3d/
    void Matrix::applyReflectionXY()
    {
        applyIdentity();
        data[2][2] = -1;
    }

    void Matrix::applyReflectionYZ()
    {
        applyIdentity();
        data[0][0] = -1;
    }

    void Matrix::applyReflectionZX()
    {
        applyIdentity();
        data[1][1] = -1;
    }
};
