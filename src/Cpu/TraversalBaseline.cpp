#include "raytracer/Cpu/Traversal.hpp"
#include "raytracer/Cpu/TraversalKernel.hpp"

namespace raytracer
{

namespace
{

struct Baseline;

} // namespace

const Traversal baselineTraversal{
    .name = "baseline",
    .closest = TraversalKernel<Baseline>::closest,
    .isOccluded = TraversalKernel<Baseline>::isOccluded,
};

} // namespace raytracer
