#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Cpu/TraversalKernel.hpp"

namespace raytracer
{

namespace
{

struct Avx512;

} // namespace

const Traversal avx512Traversal{
    .name = "avx512",
    .closest = TraversalKernel<Avx512>::closest,
    .isOccluded = TraversalKernel<Avx512>::isOccluded,
};

} // namespace raytracer
