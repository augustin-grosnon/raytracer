/*
** EPITECH PROJECT, 2024
** Bootstrap_Raytracer
** File description:
** Color.hpp
*/

#ifndef BOOTSTRAP_RAYTRACER_COLOR_HPP
    #define BOOTSTRAP_RAYTRACER_COLOR_HPP
    #include <iostream>

using color = unsigned char;

class Color {
public:
    Color();
    Color(double r, double g, double b, double a = 255.0);
    ~Color();

    double getRed() const { return _r; }
    double getGreen() const { return _g; }
    double getBlue() const { return _b; }
    double getAlpha() const { return _a; }

    void setRed(color r) { _r = r; }
    void setGreen(color g) { _g = g; }
    void setBlue(color b) { _b = b; }
    void setAlpha(color a) { _a = a; }

private:
    double _r;
    double _g;
    double _b;
    double _a;
};

inline std::ostream &operator<<(std::ostream &stream, const Color &color)
{
    int rbyte = int(255.999 * color.getRed());
    int gbyte = int(255.999 * color.getGreen());
    int bbyte = int(255.999 * color.getBlue());

    return stream << rbyte << " " << gbyte << " " << bbyte << std::endl;
}

inline Color operator+(const Color &u, const Color &v)
{
    return Color(u.getRed() + v.getRed(),
                 u.getGreen() + v.getGreen(),
                 u.getBlue() + v.getBlue());
}

inline Color operator+(const double t, const Color &v)
{
    return Color(t + v.getRed(),
                 t + v.getGreen(),
                 t + v.getBlue());
}

inline Color operator*(const double t, const Color &v)
{
    return Color(t * v.getRed(),
                 t * v.getGreen(),
                 t * v.getBlue());
}

#endif //BOOTSTRAP_RAYTRACER_COLOR_HPP
