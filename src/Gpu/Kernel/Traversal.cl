static float3 inverse_direction(float3 direction)
{
    const float3 tiny = copysign((float3)(1e-18f), direction);
    return 1 / select(direction, tiny, isless(fabs(direction), (float3)(1e-18f)));
}

static int4 hit_children(
    const __global Node* node, float3 origin, float3 inverse, float farthest, float4* distances
)
{
    const float4 x0 = (node->bounds[0] - origin.x) * inverse.x;
    const float4 x1 = (node->bounds[1] - origin.x) * inverse.x;
    const float4 y0 = (node->bounds[2] - origin.y) * inverse.y;
    const float4 y1 = (node->bounds[3] - origin.y) * inverse.y;
    const float4 z0 = (node->bounds[4] - origin.z) * inverse.z;
    const float4 z1 = (node->bounds[5] - origin.z) * inverse.z;
    const float4 enter = fmax(fmax(fmin(x0, x1), fmin(y0, y1)), fmax(fmin(z0, z1), 0.0f));
    const float4 leave = fmin(fmin(fmax(x0, x1), fmax(y0, y1)), fmin(fmax(z0, z1), farthest));

    *distances = enter;
    return (enter <= leave * 1.0000008f) & (node->bounds[0] <= node->bounds[1]);
}

static bool hit_facet(
    const __global Facet* facet, const Ray* ray, float farthest, float* distance, float2* position
)
{
    const float4 origin = facet->origin;
    const float3 edge1 = facet->edge1.xyz;
    const float3 edge2 = facet->edge2.xyz;
    const float3 p = cross(ray->direction, edge2);
    const float scale = 1 / dot(edge1, p);
    const float3 s = ray->origin - origin.xyz;
    const float u = dot(s, p) * scale;
    const float3 q = cross(s, edge1);
    const float v = dot(ray->direction, q) * scale;

    *distance = dot(edge2, q) * scale;
    *position = (float2)(u, v);

    const float limit = as_uint(origin.w) == QUAD ? max(u, v) : u + v;
    return u >= 0 && v >= 0 && limit <= 1 && *distance > 0 && *distance < farthest;
}

static Hit intersect(const Scene* scene, const Ray* ray, float farthest, bool any)
{
    Hit best = {farthest, 0, 0, 0, false};
    bool is_found = false;

#ifdef ENDLESS_COUNT
    for (uint index = 0; index < ENDLESS_COUNT; ++index)
    {
        const uint primitive = scene->order[ENDLESS_FIRST + index];
        const float distance = intersect_shape(&scene->shapes[primitive], ray, best.distance);

        if (distance < best.distance)
        {
            best = (Hit){distance, 0, 0, primitive, true};
            is_found = true;
        }
    }

    if (any && is_found)
    {
        return best;
    }
#endif

#ifdef STACK_SIZE
    const float3 inverse = inverse_direction(ray->direction);
    __local uint* stack = scene->stack;
    int depth = 0;
    uint reference = 0;

    while (true)
    {
        if (!(reference & LEAF_BIT))
        {
            const __global Node* node = &scene->nodes[reference];
            float4 distances;
            const int4 hits =
                hit_children(node, ray->origin, inverse, best.distance, &distances);
            const uint4 children = node->children;
            uint nearest = 0;
            float nearest_distance = INFINITY;
            bool has_nearest = false;

#define VISIT(lane)                                                                                \
    if (hits.lane)                                                                                 \
    {                                                                                              \
        uint other = children.lane;                                                                \
        if (distances.lane < nearest_distance)                                                     \
        {                                                                                          \
            other = nearest;                                                                       \
            nearest = children.lane;                                                               \
            nearest_distance = distances.lane;                                                     \
        }                                                                                          \
        if (has_nearest)                                                                           \
        {                                                                                          \
            stack[depth++] = other;                                                                \
        }                                                                                          \
        has_nearest = true;                                                                        \
    }

            VISIT(s0)
            VISIT(s1)
            VISIT(s2)
            VISIT(s3)

            if (has_nearest)
            {
                reference = nearest;
                continue;
            }
        }
        else
        {
            const uint first = reference & INDEX_MASK;
            const uint count = ((reference >> COUNT_SHIFT) & 7) + 1;

#ifdef HAS_SHAPES
            if (reference & SHAPE_BIT)
            {
                for (uint index = first; index < first + count; ++index)
                {
                    const uint primitive = scene->order[index];
                    const float distance =
                        intersect_shape(&scene->shapes[primitive], ray, best.distance);

                    if (distance < best.distance)
                    {
                        best = (Hit){distance, 0, 0, primitive, true};
                        is_found = true;
                    }
                }
            }
            else
#endif
            {
                for (uint index = first; index < first + count; ++index)
                {
                    float distance;
                    float2 position;

                    if (hit_facet(&scene->facets[index], ray, best.distance, &distance, &position))
                    {
                        best = (Hit){distance, position.x, position.y, scene->order[index], false};
                        is_found = true;
                    }
                }
            }

            if (any && is_found)
            {
                return best;
            }
        }

        if (depth == 0)
        {
            break;
        }

        reference = stack[--depth];
    }
#endif

    if (!is_found)
    {
        best.distance = INFINITY;
    }

    return best;
}
