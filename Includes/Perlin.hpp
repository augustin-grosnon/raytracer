/*
** EPITECH PROJECT, 2024
** preparing-raytracer
** File description:
** Perlin
*/

#ifndef PERLIN_HPP_
    #define PERLIN_HPP_
    #include "Math/Math.hpp"

namespace raytracer
{
    class Perlin {
    public:
        Perlin() {
            randvec = new Vec3[pointCount];
            for (int i = 0; i < pointCount; i++) {
                randvec[i] = unitVector(Vec3::random(-1, 1));
            }

            perm_x = perlinGeneratePerm();
            perm_y = perlinGeneratePerm();
            perm_z = perlinGeneratePerm();
        }

        ~Perlin() {
            delete[] randvec;
            delete[] perm_x;
            delete[] perm_y;
            delete[] perm_z;
        }

        double noise(const Point3 &p) const {
            auto u = p.x() - floor(p.x());
            auto v = p.y() - floor(p.y());
            auto w = p.z() - floor(p.z());

            // ! optional
            u = u*u*(3-2*u);
            v = v*v*(3-2*v);
            w = w*w*(3-2*w);

            auto i = int(floor(p.x()));
            auto j = int(floor(p.y()));
            auto k = int(floor(p.z()));
            Vec3 c[2][2][2];

            for (int di=0; di < 2; di++)
                for (int dj=0; dj < 2; dj++)
                    for (int dk=0; dk < 2; dk++)
                        c[di][dj][dk] = randvec[
                            perm_x[(i+di) & 255] ^
                            perm_y[(j+dj) & 255] ^
                            perm_z[(k+dk) & 255]
                        ];

            return perlinInterp(c, u, v, w);
        }

        double turb(const Point3 &p, int depth) const {
            auto accum = 0.0;
            auto temp_p = p;
            auto weight = 1.0;

            for (int i = 0; i < depth; i++) {
                accum += weight * noise(temp_p);
                weight *= 0.5;
                temp_p *= 2;
            }

            return fabs(accum);
        }

    private:
        static const int pointCount = 256;
        Vec3 *randvec;
        int *perm_x;
        int *perm_y;
        int *perm_z;

        static int *perlinGeneratePerm() {
            auto p = new int[pointCount];

            for (int i = 0; i < pointCount; i++)
                p[i] = i;

            permute(p, pointCount);

            return p;
        }

        static void permute(int *p, int n) {
            for (int i = n-1; i > 0; i--) {
                int target = Math::randomInt(0, i);
                int tmp = p[i];
                p[i] = p[target];
                p[target] = tmp;
            }
        }

        static double perlinInterp(const Vec3 c[2][2][2], double u, double v, double w) {
            auto uu = u*u*(3-2*u);
            auto vv = v*v*(3-2*v);
            auto ww = w*w*(3-2*w);
            auto accum = 0.0;

            for (int i=0; i < 2; i++)
                for (int j=0; j < 2; j++)
                    for (int k=0; k < 2; k++) {
                        Vec3 weight_v(u-i, v-j, w-k);
                        accum += (i*uu + (1-i)*(1-uu))
                            * (j*vv + (1-j)*(1-vv))
                            * (k*ww + (1-k)*(1-ww))
                            * dot(c[i][j][k], weight_v);
                    }

            return accum;
        }
    };
};

#endif /*!PERLIN_HPP_ */
