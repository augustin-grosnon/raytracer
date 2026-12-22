#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Cpu/TraversalKernel.hpp"

namespace raytracer
{

namespace
{

struct Avx2;

} // namespace

const Traversal avx2Traversal{
    .name = "avx2",
    .closest = TraversalKernel<Avx2>::closest,
    .isOccluded = TraversalKernel<Avx2>::isOccluded,
};

} // namespace raytracer
