/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Color.cpp
*/

#include "../includes/Color.hpp"

Color::Color()
    : _r(0), _g(0), _b(0), _a(255) {}

Color::Color(double r, double g, double b, double a)
    : _r(r), _g(g), _b(b), _a(a) {}

Color::~Color() {}
