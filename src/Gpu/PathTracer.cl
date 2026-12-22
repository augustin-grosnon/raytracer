#define NONE (-1)
#define PI M_PI_F
#define UNIFORM_DENSITY (1 / (4 * PI))
#define ROULETTE_PATIENCE 3
#define SMOOTHEST_ALPHA 1e-3f
#define TILE_SIZE 16

#define LEAF_BIT (1u << 31)
#define SHAPE_BIT (1u << 30)
#define COUNT_SHIFT 27
#define INDEX_MASK ((1u << COUNT_SHIFT) - 1)

enum { SOLID, CHECKER, NOISE, TURBULENCE, MARBLE, IMAGE };
enum { DIFFUSE, METAL, GLASS, PLASTIC, LIGHT, BOUNDARY };
enum { TRIANGLE, QUAD };
enum { SPHERE, CYLINDER, CONE, TORUS, INFINITE_CYLINDER, INFINITE_CONE };
enum { FACET_LIGHT, SPHERE_LIGHT, ENVIRONMENT_LIGHT };

typedef struct
{
    float x, y, z;
} Packed;

typedef struct
{
    float x, y;
} Packed2;

typedef struct
{
    Packed x, y, z, translation;
} Transform;

typedef struct
{
    Packed origin, corner, step_x, step_y, lens_x, lens_y;
} Camera;

typedef struct
{
    uint kind;
    Packed color;
    float frequency;
    uint even, odd, image;
} Texture;

typedef struct
{
    uint kind;
    uint texture;
    float roughness;
    float refractive_index;
    float intensity;
    int normal_map;
} Material;

typedef struct
{
    float density;
    uint texture;
} Medium;

typedef struct
{
    float4 origin;
    float4 edge1;
    float4 edge2;
} Facet;

typedef struct
{
    Packed normals[3];
    Packed2 uvs[3];
    uint material;
    int medium;
    int light;
} Attributes;

typedef struct
{
    Transform to_world;
    Transform to_object;
    uint kind;
    float tube_radius;
    uint material;
    int medium;
    int light;
} Shape;

typedef struct
{
    uint kind;
    uint primitive;
    float probability;
    float area;
    Packed center;
    float radius;
} Light;

typedef struct
{
    float threshold;
    uint alias;
    float probability;
} AliasEntry;

typedef struct
{
    uint offset;
    int width, height;
} ImageInfo;

typedef struct
{
    Packed gradients[256];
    uint permutations[3][256];
} NoiseTable;

typedef struct
{
    float4 bounds[6];
    uint4 children;
    uint4 unused;
} Node;

#define CHECK_SIZE(type) typedef char type##_layout_matches[sizeof(type) == SIZE_##type ? 1 : -1]

CHECK_SIZE(Camera);
CHECK_SIZE(Texture);
CHECK_SIZE(Material);
CHECK_SIZE(Medium);
CHECK_SIZE(Facet);
CHECK_SIZE(Attributes);
CHECK_SIZE(Shape);
CHECK_SIZE(Light);
CHECK_SIZE(AliasEntry);
CHECK_SIZE(ImageInfo);
CHECK_SIZE(NoiseTable);
CHECK_SIZE(Node);

typedef struct
{
    const __global Node* nodes;
    const __global Facet* facets;
    const __global uint* order;
    const __global Attributes* attributes;
    const __global Shape* shapes;
    const __global Material* materials;
    const __global Texture* textures;
    const __global Medium* media;
    const __global Light* lights;
    const __global AliasEntry* light_choice;
    const __global AliasEntry* environment_choice;
    const __global Packed* environment;
    const __global ImageInfo* images;
    const __global uchar4* texels;
    const __global NoiseTable* noise;
#ifdef STACK_SIZE
    __local uint* stack;
#endif
} Scene;

typedef struct
{
    float3 origin;
    float3 direction;
} Ray;

typedef struct
{
    float distance;
    float u, v;
    uint primitive;
    bool is_shape;
} Hit;

typedef struct
{
    float3 tangent, bitangent, normal;
} Basis;

typedef struct
{
    float3 point;
    float3 outward;
    Basis shading;
    float2 uv;
    uint material;
    int medium;
    int light;
    float reach;
    bool is_front;
} Surface;

typedef struct
{
    uint seed;
    uint reversed_sample;
    uint dimension;
} Sampler;

#define UNPACK(value) ((float3)((value).x, (value).y, (value).z))

static float3 transform_vector(const __global Transform* transform, float3 value)
{
    return UNPACK(transform->x) * value.x + UNPACK(transform->y) * value.y +
           UNPACK(transform->z) * value.z;
}

static float3 transform_point(const __global Transform* transform, float3 value)
{
    return transform_vector(transform, value) + UNPACK(transform->translation);
}

static float3 transform_transposed(const __global Transform* transform, float3 value)
{
    return (float3)(
        dot(UNPACK(transform->x), value),
        dot(UNPACK(transform->y), value),
        dot(UNPACK(transform->z), value)
    );
}

static float largest(float3 value)
{
    return max(value.x, max(value.y, value.z));
}

static float luminance(float3 color)
{
    return dot(color, (float3)(0.2126f, 0.7152f, 0.0722f));
}

static float square(float value)
{
    return value * value;
}

static Basis basis_around(float3 normal)
{
    const float sign = copysign(1.0f, normal.z);
    const float a = -1 / (sign + normal.z);
    const float b = normal.x * normal.y * a;

    return (Basis){
        (float3)(1 + sign * normal.x * normal.x * a, sign * b, -sign * normal.x),
        (float3)(b, sign + normal.y * normal.y * a, -normal.y),
        normal,
    };
}

static float3 to_world(const Basis* basis, float3 value)
{
    return basis->tangent * value.x + basis->bitangent * value.y + basis->normal * value.z;
}

static float3 to_local(const Basis* basis, float3 value)
{
    return (float3)(
        dot(value, basis->tangent), dot(value, basis->bitangent), dot(value, basis->normal)
    );
}

static uint mix_bits(uint value)
{
    value ^= value >> 16;
    value *= 0x85ebca6bu;
    value ^= value >> 13;
    value *= 0xc2b2ae35u;
    value ^= value >> 16;
    return value;
}

static uint combine_bits(uint seed, uint value)
{
    return seed ^ (value + 0x9e3779b9u + (seed << 6) + (seed >> 2));
}

static uint reverse_bits(uint value)
{
    value = (value << 16) | (value >> 16);
    value = ((value & 0x00ff00ffu) << 8) | ((value >> 8) & 0x00ff00ffu);
    value = ((value & 0x0f0f0f0fu) << 4) | ((value >> 4) & 0x0f0f0f0fu);
    value = ((value & 0x33333333u) << 2) | ((value >> 2) & 0x33333333u);
    return ((value & 0x55555555u) << 1) | ((value >> 1) & 0x55555555u);
}

static uint reversed_sobol(uint index)
{
    index ^= index >> 16;
    index ^= (index & 0xff00ff00u) >> 8;
    index ^= (index & 0xf0f0f0f0u) >> 4;
    index ^= (index & 0xccccccccu) >> 2;
    index ^= (index & 0xaaaaaaaau) >> 1;
    return index;
}

static uint scramble_reversed(uint value, uint seed)
{
    value ^= value * 0x3d20adeau;
    value += seed;
    value *= (seed >> 16) | 1;
    value ^= value * 0x05526c56u;
    value ^= value * 0x53a22864u;
    return value;
}

static float to_unit(uint value)
{
    return (value >> 8) * 0x1p-24f;
}

static float2 next_2d(Sampler* sampler)
{
    const uint seed = mix_bits(combine_bits(sampler->seed, sampler->dimension++));
    const uint index = reverse_bits(scramble_reversed(sampler->reversed_sample, seed));

    return (float2)(
        to_unit(reverse_bits(scramble_reversed(index, mix_bits(seed + 1)))),
        to_unit(reverse_bits(scramble_reversed(reversed_sobol(index), mix_bits(seed + 2))))
    );
}

static float next_1d(Sampler* sampler)
{
    const uint seed = mix_bits(combine_bits(sampler->seed, sampler->dimension++));
    const uint index = reverse_bits(scramble_reversed(sampler->reversed_sample, seed));

    return to_unit(reverse_bits(scramble_reversed(index, mix_bits(seed + 1))));
}

static float next_independent(Sampler* sampler)
{
    return to_unit(
        mix_bits(combine_bits(sampler->seed, sampler->dimension++) ^ sampler->reversed_sample)
    );
}

#ifdef HAS_SHAPES
static float2 solve_quadratic(float a, float half_b, float c)
{
    if (fabs(a) < 1e-12f)
    {
        return (float2)(half_b == 0 ? INFINITY : -c / (2 * half_b), INFINITY);
    }

    const float discriminant = half_b * half_b - a * c;

    if (discriminant < 0)
    {
        return (float2)(INFINITY);
    }

    const float q = -(half_b + copysign(sqrt(discriminant), half_b));
    const float first = q / a;
    const float second = q == 0 ? first : c / q;

    return (float2)(min(first, second), max(first, second));
}

static float intersect_sphere(float3 origin, float3 direction)
{
    const float a = dot(direction, direction);
    const float b = dot(origin, direction);
    const float3 closest = origin - direction * (b / a);
    const float discriminant = 1 - dot(closest, closest);

    if (discriminant < 0)
    {
        return INFINITY;
    }

    const float q = -(b + copysign(sqrt(a * discriminant), b));
    const float first = q / a;
    const float second = (dot(origin, origin) - 1) / q;
    const float nearest = min(first, second);
    const float farthest = max(first, second);

    return nearest > 0 ? nearest : (farthest > 0 ? farthest : INFINITY);
}

static float consider_side(float nearest, float distance, float3 origin, float3 direction)
{
    const float y = origin.y + direction.y * distance;
    return distance > 0 && distance < nearest && y >= 0 && y <= 1 ? distance : nearest;
}

static float consider_cap(float nearest, float height, float3 origin, float3 direction)
{
    const float distance = (height - origin.y) / direction.y;
    const float2 point = origin.xz + direction.xz * distance;
    return distance > 0 && distance < nearest && dot(point, point) <= 1 ? distance : nearest;
}

static float2 cylinder_roots(float3 o, float3 d)
{
    return solve_quadratic(dot(d.xz, d.xz), dot(o.xz, d.xz), dot(o.xz, o.xz) - 1);
}

static float2 cone_roots(float3 o, float3 d)
{
    return solve_quadratic(
        dot(d.xz, d.xz) - d.y * d.y, dot(o.xz, d.xz) - o.y * d.y, dot(o.xz, o.xz) - o.y * o.y
    );
}

static float nearest_root(float2 roots)
{
    return roots.x > 0 ? roots.x : (roots.y > 0 ? roots.y : INFINITY);
}

static float torus_distance(float3 point, float tube_radius)
{
    const float ring = sqrt(dot(point.xy, point.xy)) - 1;
    return sqrt(ring * ring + point.z * point.z) - tube_radius;
}

static float intersect_torus(float3 origin, float3 direction, float tube_radius)
{
    const float precision = 2e-5f;
    const float speed = length(direction);
    direction /= speed;

    const float reach = 1 + tube_radius + 1e-3f;
    const float b = dot(origin, direction);
    const float discriminant = b * b - dot(origin, origin) + reach * reach;

    if (discriminant < 0)
    {
        return INFINITY;
    }

    const float exit = sqrt(discriminant) - b;
    float distance = max(0.0f, -b - sqrt(discriminant));

    if (distance == 0 && fabs(torus_distance(origin, tube_radius)) < 4 * precision)
    {
        distance = 8 * precision;
    }

    for (int step = 0; step < 192 && distance < exit; ++step)
    {
        const float gap = fabs(torus_distance(origin + direction * distance, tube_radius));

        if (gap < precision)
        {
            return distance / speed;
        }

        distance += gap;
    }

    return INFINITY;
}

static float intersect_shape(const __global Shape* shape, const Ray* ray, float farthest)
{
    const float3 o = transform_point(&shape->to_object, ray->origin);
    const float3 d = transform_vector(&shape->to_object, ray->direction);
    float distance = INFINITY;

    switch (shape->kind)
    {
    case SPHERE:
        distance = intersect_sphere(o, d);
        break;

    case CYLINDER:
    {
        const float2 roots = cylinder_roots(o, d);
        distance = consider_side(distance, roots.x, o, d);
        distance = consider_side(distance, roots.y, o, d);
        distance = consider_cap(distance, 0, o, d);
        distance = consider_cap(distance, 1, o, d);
        break;
    }

    case CONE:
    {
        const float2 roots = cone_roots(o - (float3)(0, 1, 0), d);
        distance = consider_side(distance, roots.x, o, d);
        distance = consider_side(distance, roots.y, o, d);
        distance = consider_cap(distance, 0, o, d);
        break;
    }

    case TORUS:
        distance = intersect_torus(o, d, shape->tube_radius);
        break;

    case INFINITE_CYLINDER:
        distance = nearest_root(cylinder_roots(o, d));
        break;

    case INFINITE_CONE:
        distance = nearest_root(cone_roots(o, d));
        break;
    }

    return distance < farthest ? distance : INFINITY;
}

static float around_y(float3 point)
{
    return (atan2(-point.z, point.x) + PI) / (2 * PI);
}

static float3 shape_point(
    const __global Shape* shape, float3 position, float3* outward, float3* along, float2* uv
)
{
    float3 in_object = transform_point(&shape->to_object, position);
    const float radius = length(in_object.xz);
    float3 normal = (float3)(0, 1, 0);
    float3 tangent = (float3)(in_object.z, 0, -in_object.x);
    float cap = 0;
    *uv = (float2)(around_y(in_object), 0);

    switch (shape->kind)
    {
    case SPHERE:
        in_object = normalize(in_object);
        normal = in_object;
        uv->y = acos(clamp(-in_object.y, -1.0f, 1.0f)) / PI;
        break;

    case CYLINDER:
        if (min(fabs(in_object.y), fabs(in_object.y - 1)) < fabs(radius - 1))
        {
            cap = in_object.y < 0.5f ? -1 : 1;
            break;
        }

        normal = (float3)(in_object.x, 0, in_object.z);
        uv->y = in_object.y;
        break;

    case CONE:
        if (fabs(in_object.y) < fabs(radius - (1 - in_object.y)))
        {
            cap = -1;
            break;
        }

        normal = (float3)(in_object.x, radius, in_object.z);
        uv->y = in_object.y;
        break;

    case TORUS:
    {
        const float to_axis = length(in_object.xy);
        normal = in_object - (float3)(in_object.xy / to_axis, 0);
        tangent = (float3)(-in_object.y, in_object.x, 0);
        *uv = ((float2)(atan2(in_object.y, in_object.x), atan2(in_object.z, to_axis - 1)) + PI) / (2 * PI);
        break;
    }

    case INFINITE_CYLINDER:
        normal = (float3)(in_object.x, 0, in_object.z);
        uv->y = in_object.y - floor(in_object.y);
        break;

    case INFINITE_CONE:
        normal = (float3)(in_object.x, -in_object.y, in_object.z);
        uv->y = in_object.y - floor(in_object.y);
        break;
    }

    if (cap != 0)
    {
        normal = (float3)(0, cap, 0);
        tangent = (float3)(1, 0, 0);
        *uv = (float2)(in_object.x + 1, 1 - cap * in_object.z) / 2;
    }

    if (dot(tangent, tangent) == 0)
    {
        tangent = (float3)(1, 0, 0);
    }

    if (dot(normal, normal) == 0)
    {
        normal = (float3)(0, 1, 0);
    }

    *outward = normalize(transform_transposed(&shape->to_object, normal));
    *along = normalize(transform_vector(&shape->to_world, tangent));
    return transform_point(&shape->to_world, in_object);
}
#endif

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

#ifdef HAS_NOISE
static float noise(const Scene* scene, float3 point)
{
    const float3 cell = floor(point);
    const float3 offset = point - cell;
    const float3 weight = offset * offset * (3 - 2 * offset);
    const int3 base = convert_int3(cell);
    float sum = 0;

    for (int corner = 0; corner < 8; ++corner)
    {
        const int3 step = (int3)(corner & 1, (corner >> 1) & 1, corner >> 2);
        const uint3 index = as_uint3(base + step) & 255;
        const uint hash = scene->noise->permutations[0][index.x] ^
                          scene->noise->permutations[1][index.y] ^
                          scene->noise->permutations[2][index.z];
        const float3 share = select(1 - weight, weight, step == 1);

        sum += share.x * share.y * share.z *
               dot(UNPACK(scene->noise->gradients[hash]), offset - convert_float3(step));
    }

    return sum;
}

static float turbulence(const Scene* scene, float3 point)
{
    float sum = 0;
    float weight = 1;

    for (int octave = 0; octave < 7; ++octave)
    {
        sum += weight * noise(scene, point);
        weight *= 0.5f;
        point *= 2;
    }

    return fabs(sum);
}
#endif

#ifdef HAS_IMAGES
static float3 to_linear(float3 value)
{
    return select(
        pow((value + 0.055f) / 1.055f, (float3)(2.4f)),
        value / 12.92f,
        islessequal(value, (float3)(0.04045f))
    );
}

static int wrap(int value, int size)
{
    const int remainder = value % size;
    return remainder < 0 ? remainder + size : remainder;
}

static float3 texel(const Scene* scene, uint image, int x, int y, bool is_color)
{
    const ImageInfo info = scene->images[image];
    const uchar4 value =
        scene->texels[info.offset + wrap(y, info.height) * info.width + wrap(x, info.width)];
    const float3 color = convert_float3(value.xyz) / 255;
    return is_color ? to_linear(color) : color;
}

static float3 sample_image(const Scene* scene, uint image, float2 uv, bool is_color)
{
    const float x = uv.x * scene->images[image].width - 0.5f;
    const float y = (1 - uv.y) * scene->images[image].height - 0.5f;
    const int left = (int)floor(x);
    const int top = (int)floor(y);
    const float right = x - left;
    const float bottom = y - top;

    return mix(
        mix(texel(scene, image, left, top, is_color),
            texel(scene, image, left + 1, top, is_color),
            right),
        mix(texel(scene, image, left, top + 1, is_color),
            texel(scene, image, left + 1, top + 1, is_color),
            right),
        bottom
    );
}
#endif

static float3 texture_color(const Scene* scene, uint index, float2 uv, float3 point)
{
#ifdef HAS_CHECKER
    while (scene->textures[index].kind == CHECKER)
    {
        const __global Texture* checker = &scene->textures[index];
        const int3 cell = convert_int3(floor(point * checker->frequency));
        index = (cell.x + cell.y + cell.z) & 1 ? checker->odd : checker->even;
    }
#endif

    const __global Texture* texture = &scene->textures[index];
    const float3 color = UNPACK(texture->color);

    switch (texture->kind)
    {
#ifdef HAS_NOISE
    case NOISE:
        return color * (0.5f * (1 + noise(scene, point * texture->frequency)));

    case TURBULENCE:
        return color * turbulence(scene, point * texture->frequency);

    case MARBLE:
        return color *
               (0.5f * (1 + sin(texture->frequency * point.z + 10 * turbulence(scene, point))));
#endif

#ifdef HAS_IMAGES
    case IMAGE:
        return color * sample_image(scene, texture->image, uv, true);
#endif
    }

    return color;
}

static float3 offset_point(float3 point, float3 outward, float3 direction, float reach)
{
    const float distance = max(1e-5f, 1e-5f * reach);
    return point + outward * (dot(direction, outward) < 0 ? -distance : distance);
}

static float largest_magnitude(float3 value)
{
    return largest(fabs(value));
}

static Surface surface_at(const Scene* scene, const Ray* ray, const Hit* hit)
{
    Surface result;
    float3 normal;
    float3 tangent;

#ifdef HAS_SHAPES
    if (hit->is_shape)
    {
        const __global Shape* shape = &scene->shapes[hit->primitive];
        result.point = shape_point(
            shape, ray->origin + ray->direction * hit->distance, &normal, &tangent, &result.uv
        );
        result.outward = normal;
        result.material = shape->material;
        result.medium = shape->medium;
        result.light = shape->light;
        result.reach = max(
            max(largest_magnitude(result.point), largest_magnitude(UNPACK(shape->to_world.x))),
            max(largest_magnitude(UNPACK(shape->to_world.y)),
                largest_magnitude(UNPACK(shape->to_world.z)))
        );
    }
    else
#endif
    {
        const __global Attributes* attributes = &scene->attributes[hit->primitive];
        const __global Facet* facet = &scene->facets[FACET_COUNT + hit->primitive];
        const float3 edge1 = facet->edge1.xyz;
        const float3 edge2 = facet->edge2.xyz;
        const float2 a = (float2)(attributes->uvs[0].x, attributes->uvs[0].y);
        const float2 along1 = (float2)(attributes->uvs[1].x, attributes->uvs[1].y) - a;
        const float2 along2 = (float2)(attributes->uvs[2].x, attributes->uvs[2].y) - a;
        const float determinant = along1.x * along2.y - along2.x * along1.y;
        const float3 normal_a = UNPACK(attributes->normals[0]);
        const float3 smooth = normal_a + (UNPACK(attributes->normals[1]) - normal_a) * hit->u +
                              (UNPACK(attributes->normals[2]) - normal_a) * hit->v;

        result.point = facet->origin.xyz + edge1 * hit->u + edge2 * hit->v;
        result.outward = normalize(cross(edge1, edge2));
        result.uv = a + along1 * hit->u + along2 * hit->v;
        result.material = attributes->material;
        result.medium = attributes->medium;
        result.light = attributes->light;
        result.reach = largest_magnitude(result.point);
        normal = dot(smooth, smooth) > 0 ? normalize(smooth) : result.outward;
        tangent = determinant == 0 ? edge1 : (edge1 * along2.y - edge2 * along1.y) / determinant;
    }

    result.is_front = dot(ray->direction, result.outward) < 0;

    const float3 facing = result.is_front ? normal : -normal;

#ifdef HAS_NORMAL_MAPS
    const int map = scene->materials[result.material].normal_map;

    if (map != NONE)
    {
        const float3 along = tangent - normal * dot(normal, tangent);
        Basis basis = basis_around(facing);

        if (dot(along, along) >= 1e-12f)
        {
            basis.tangent = normalize(along);
            basis.bitangent = cross(normal, basis.tangent);
        }

        const float3 in_object = sample_image(scene, map, result.uv, false) * 2 - 1;
        result.shading = basis_around(normalize(to_world(&basis, in_object)));
    }
    else
#endif
    {
        result.shading = basis_around(facing);
    }

    if (dot(result.shading.normal, ray->direction) >= 0)
    {
        result.shading = basis_around(result.is_front ? result.outward : -result.outward);
    }

    return result;
}

static float fifth_power(float value)
{
    return square(square(value)) * value;
}

static float schlick(float reflectance, float cosine)
{
    return reflectance + (1 - reflectance) * fifth_power(clamp(1 - cosine, 0.0f, 1.0f));
}

static float dielectric_reflectance(float cosine_in, float ratio)
{
    const float sine_squared = ratio * ratio * (1 - cosine_in * cosine_in);

    if (sine_squared >= 1)
    {
        return 1;
    }

    const float cosine_out = sqrt(1 - sine_squared);
    const float parallel = (cosine_in - ratio * cosine_out) / (cosine_in + ratio * cosine_out);
    const float perpendicular = (ratio * cosine_in - cosine_out) / (ratio * cosine_in + cosine_out);

    return (square(parallel) + square(perpendicular)) / 2;
}

static float masking_lambda(float cosine, float alpha_squared)
{
    const float cosine_squared = cosine * cosine;
    return (sqrt(1 + alpha_squared * (1 - cosine_squared) / cosine_squared) - 1) / 2;
}

typedef struct
{
    uint kind;
    float3 color;
    float alpha;
    float ratio;
} Bsdf;

static bool is_exact(const Bsdf* bsdf)
{
    return bsdf->kind == GLASS || (bsdf->kind == METAL && bsdf->alpha < SMOOTHEST_ALPHA);
}

static float coat_share(float coat, float3 color)
{
    return coat / (coat + (1 - coat) * max(luminance(color), 0.05f));
}

static float3 evaluate_bsdf(const Bsdf* bsdf, float3 out, float3 in, float* density)
{
    *density = 0;

    if (is_exact(bsdf) || in.z <= 0 || out.z <= 0)
    {
        return (float3)(0);
    }

    if (bsdf->kind == DIFFUSE)
    {
        *density = in.z / PI;
        return bsdf->color * *density;
    }

#ifdef HAS_GLOSS
    const float alpha_squared = square(max(bsdf->alpha, SMOOTHEST_ALPHA));
    const float3 halfway = normalize(out + in);
    const float base = halfway.z * halfway.z * (alpha_squared - 1) + 1;
    const float distribution = alpha_squared / (PI * base * base) / (4 * out.z);
    const float lambda_out = masking_lambda(out.z, alpha_squared);
    const float specular = distribution / (1 + lambda_out + masking_lambda(in.z, alpha_squared));
    const float specular_density = distribution / (1 + lambda_out);
    const float cosine = dot(out, halfway);

    if (bsdf->kind == METAL)
    {
        const float grazing = fifth_power(clamp(1 - cosine, 0.0f, 1.0f));
        *density = specular_density;
        return (bsdf->color + (1 - bsdf->color) * grazing) * specular;
    }

    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    const float coat = schlick(normal, out.z);
    const float diffuse =
        (1 - coat) * (1 - schlick(normal, in.z)) / (1 - (normal + (1 - normal) / 21));
    const float share = coat_share(coat, bsdf->color);

    *density = share * specular_density + (1 - share) * in.z / PI;
    return schlick(normal, cosine) * specular + bsdf->color * (diffuse * in.z / PI);
#else
    return (float3)(0);
#endif
}

static bool sample_bsdf(
    const Bsdf* bsdf, float3 out, Sampler* sampler, float3* in, float3* weight, float* density
)
{
    *density = 0;

    if (out.z <= 0)
    {
        return false;
    }

    if (bsdf->kind == GLASS)
    {
        const float ratio = bsdf->ratio;

        if (next_1d(sampler) < dielectric_reflectance(out.z, ratio))
        {
            *in = (float3)(-out.x, -out.y, out.z);
            *weight = (float3)(1);
            return true;
        }

        const float sine_squared = ratio * ratio * (1 - out.z * out.z);
        *in = (float3)(-out.x * ratio, -out.y * ratio, -sqrt(max(0.0f, 1 - sine_squared)));
        *weight = bsdf->color;
        return true;
    }

    if (is_exact(bsdf))
    {
        const float grazing = fifth_power(clamp(1 - out.z, 0.0f, 1.0f));
        *in = (float3)(-out.x, -out.y, out.z);
        *weight = bsdf->color + (1 - bsdf->color) * grazing;
        return true;
    }

#ifdef HAS_GLOSS
    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    const bool is_specular =
        bsdf->kind == METAL ||
        (bsdf->kind == PLASTIC &&
         next_1d(sampler) < coat_share(schlick(normal, out.z), bsdf->color));
#else
    const bool is_specular = false;
#endif
    const float2 random = next_2d(sampler);

    if (is_specular)
    {
        const float alpha = max(bsdf->alpha, SMOOTHEST_ALPHA);
        const float3 stretched = normalize((float3)(out.xy * alpha, out.z));
        const float angle = 2 * PI * random.x;
        const float z = (1 - random.y) * (1 + stretched.z) - stretched.z;
        const float sine = sqrt(clamp(1 - z * z, 0.0f, 1.0f));
        const float3 halfway = (float3)(sine * cos(angle), sine * sin(angle), z) + stretched;
        const float3 facet = normalize((float3)(halfway.xy * alpha, max(halfway.z, 1e-6f)));
        *in = facet * (2 * dot(out, facet)) - out;
    }
    else
    {
        const float radius = sqrt(random.x);
        const float angle = 2 * PI * random.y;
        *in = (float3)(radius * cos(angle), radius * sin(angle), sqrt(max(0.0f, 1 - random.x)));
    }

    const float3 reflected = evaluate_bsdf(bsdf, out, *in, density);
    *weight = reflected / *density;
    return *density > 0;
}

static uint pick(const __global AliasEntry* entries, uint count, float random)
{
    const float position = random * count;
    const uint index = min((uint)position, count - 1);
    return position - index < entries[index].threshold ? index : entries[index].alias;
}

static float cap_height(float sine_squared)
{
    return sine_squared / (1 + sqrt(1 - sine_squared));
}

static float balance(float density, float other)
{
    return 1 / (1 + square(other / density));
}

#ifdef HAS_ENVIRONMENT_IMAGE
static uint environment_texel(float3 direction)
{
    const float turn =
        atan2(-direction.z, direction.x) / (2 * PI) + 0.5f + ENVIRONMENT_ROTATION / 360;
    const float column = (turn - floor(turn)) * ENVIRONMENT_WIDTH;
    const float row = acos(clamp(direction.y, -1.0f, 1.0f)) / PI * ENVIRONMENT_HEIGHT;

    return min((int)row, ENVIRONMENT_HEIGHT - 1) * ENVIRONMENT_WIDTH +
           min((int)column, ENVIRONMENT_WIDTH - 1);
}

static float environment_scale(const Scene* scene, uint texel, float sine)
{
    return scene->lights[LIGHT_COUNT - 1].probability *
           scene->environment_choice[texel].probability *
           ((float)ENVIRONMENT_WIDTH * ENVIRONMENT_HEIGHT) / (2 * PI * PI * max(sine, 1e-6f));
}
#endif

static float3 environment_light(const Scene* scene, float3 direction, float* density)
{
    const float3 color = (float3)(ENVIRONMENT_COLOR);
#ifdef HAS_ENVIRONMENT_IMAGE
    const uint texel = environment_texel(direction);
    const float sine = sqrt(max(0.0f, 1 - direction.y * direction.y));
    *density = environment_scale(scene, texel, sine);
    return color * UNPACK(scene->environment[texel]);
#else
    *density = 0;
    return color;
#endif
}

#if LIGHT_COUNT > 0
static bool sample_light(
    const Scene* scene, float3 from, Sampler* sampler, float3* direction, float* distance,
    float3* radiance, float* density
)
{
    const uint choice =
        LIGHT_COUNT == 1 ? 0 : pick(scene->light_choice, LIGHT_COUNT, next_1d(sampler));
    const __global Light* light = &scene->lights[choice];

    if (light->kind == FACET_LIGHT)
    {
        const __global Facet* facet = &scene->facets[FACET_COUNT + light->primitive];
        const __global Attributes* attributes = &scene->attributes[light->primitive];
        float2 position = next_2d(sampler);

        if (as_uint(facet->origin.w) == TRIANGLE)
        {
            const float root = sqrt(position.x);
            position = (float2)(1 - root, position.y * root);
        }

        const float3 edge1 = facet->edge1.xyz;
        const float3 edge2 = facet->edge2.xyz;
        const float3 point = facet->origin.xyz + edge1 * position.x + edge2 * position.y;
        const float3 to_light = point - from;
        const float distance_squared = dot(to_light, to_light);
        *distance = sqrt(distance_squared);
        *direction = to_light / *distance;

        const float cosine = -dot(*direction, normalize(cross(edge1, edge2)));

        if (!(cosine > 1e-6f))
        {
            return false;
        }

        const float2 a = (float2)(attributes->uvs[0].x, attributes->uvs[0].y);
        const float2 b = (float2)(attributes->uvs[1].x, attributes->uvs[1].y);
        const float2 c = (float2)(attributes->uvs[2].x, attributes->uvs[2].y);
        const __global Material* material = &scene->materials[attributes->material];

        *radiance = texture_color(
                        scene,
                        material->texture,
                        a + (b - a) * position.x + (c - a) * position.y,
                        point
                    ) *
                    material->intensity;
        *density = light->probability * distance_squared / (cosine * light->area);
        return true;
    }

#ifdef HAS_SHAPES
    if (light->kind == SPHERE_LIGHT)
    {
        const float2 random = next_2d(sampler);
        const float3 to_center = UNPACK(light->center) - from;
        const float distance_squared = dot(to_center, to_center);
        const float radius_squared = square(light->radius);

        if (distance_squared <= radius_squared)
        {
            return false;
        }

        const float to_middle = sqrt(distance_squared);
        const float cap = cap_height(radius_squared / distance_squared);
        const float height = random.x * cap;
        const float sine_squared = height * (2 - height);
        const float sine = sqrt(sine_squared);
        const float angle = 2 * PI * random.y;
        const Basis basis = basis_around(to_center / to_middle);
        *direction =
            to_world(&basis, (float3)(sine * cos(angle), sine * sin(angle), 1 - height));
        *distance = to_middle * (1 - height) -
                    sqrt(max(0.0f, radius_squared - distance_squared * sine_squared));

        const __global Shape* shape = &scene->shapes[light->primitive];
        const __global Material* material = &scene->materials[shape->material];
        const float3 point = from + *direction * *distance;
        const float3 in_object = normalize(transform_point(&shape->to_object, point));
        const float2 uv =
            (float2)(around_y(in_object), acos(clamp(-in_object.y, -1.0f, 1.0f)) / PI);

        *radiance = texture_color(scene, material->texture, uv, point) * material->intensity;
        *density = light->probability / (2 * PI * cap);
        return true;
    }
#endif

#ifdef HAS_ENVIRONMENT_IMAGE
    const uint texel = pick(
        scene->environment_choice, ENVIRONMENT_WIDTH * ENVIRONMENT_HEIGHT, next_1d(sampler)
    );
    const float2 random = next_2d(sampler);
    const float column = (texel % ENVIRONMENT_WIDTH + random.x) / ENVIRONMENT_WIDTH;
    const float inclination = (texel / ENVIRONMENT_WIDTH + random.y) / ENVIRONMENT_HEIGHT * PI;
    const float azimuth = (column - 0.5f - ENVIRONMENT_ROTATION / 360) * 2 * PI;
    const float sine = sin(inclination);

    *direction = (float3)(sine * cos(azimuth), cos(inclination), -sine * sin(azimuth));
    *distance = INFINITY;
    *radiance = (float3)(ENVIRONMENT_COLOR) * UNPACK(scene->environment[texel]);
    *density = environment_scale(scene, texel, sine);
    return true;
#else
    return false;
#endif
}
#endif

static float light_density(
    const Scene* scene, float3 from, float3 direction, const Surface* surface
)
{
    if (surface->light == NONE)
    {
        return 0;
    }

    const __global Light* light = &scene->lights[surface->light];

    if (light->kind == SPHERE_LIGHT)
    {
        const float3 to_center = UNPACK(light->center) - from;
        const float sine_squared = square(light->radius) / dot(to_center, to_center);
        return sine_squared < 1 ? light->probability / (2 * PI * cap_height(sine_squared)) : 0;
    }

    const float3 to_light = surface->point - from;
    const float cosine = max(fabs(dot(direction, surface->outward)), 1e-6f);
    return light->probability * dot(to_light, to_light) / (cosine * light->area);
}

static uint across(const Surface* surface, float3 direction, uint media)
{
    if (surface->medium == NONE)
    {
        return media;
    }

    const uint bit = 1u << surface->medium;
    return dot(direction, surface->outward) < 0 ? media | bit : media & ~bit;
}

#ifdef HAS_MEDIA
static uint lowest_medium(uint media)
{
    return 31 - clz(media & -media);
}

static float total_density(const Scene* scene, uint media)
{
    float total = 0;

    for (; media != 0; media &= media - 1)
    {
        total += scene->media[lowest_medium(media)].density;
    }

    return total;
}

static float3 medium_color(const Scene* scene, uint media, float3 point, Sampler* sampler)
{
    uint index = lowest_medium(media);

    if ((media & (media - 1)) != 0)
    {
        float remaining = next_1d(sampler) * total_density(scene, media);

        for (; media != 0; media &= media - 1)
        {
            index = lowest_medium(media);
            remaining -= scene->media[index].density;

            if (remaining <= 0)
            {
                break;
            }
        }
    }

    return texture_color(scene, scene->media[index].texture, (float2)(0), point);
}
#endif

static float visibility(const Scene* scene, Ray ray, float distance, uint media)
{
    float remaining = distance * 0.9999f;

#ifdef HAS_MEDIA
    float optical_depth = 0;

    while (true)
    {
        const Hit hit = intersect(scene, &ray, INFINITY, false);
        const float segment = min(hit.distance, remaining);

        if (media != 0)
        {
            optical_depth += total_density(scene, media) * segment;
        }

        if (hit.distance >= remaining)
        {
            return exp(-optical_depth);
        }

        const Surface surface = surface_at(scene, &ray, &hit);

        if (scene->materials[surface.material].kind != BOUNDARY)
        {
            return 0;
        }

        media = across(&surface, ray.direction, media);
        ray.origin = offset_point(surface.point, surface.outward, ray.direction, surface.reach);
        remaining -= segment;
    }
#else
    return isinf(intersect(scene, &ray, remaining, true).distance) ? 1 : 0;
#endif
}

typedef struct
{
    Ray ray;
    float3 throughput;
    float3 radiance;
    float3 albedo;
    float3 normal;
    float density;
    uint media;
    int bounce;
    bool is_exact;
    bool is_first;
} Path;

static void describe(Path* path, float3 albedo, float3 normal)
{
    if (path->is_first)
    {
        path->albedo = albedo;
        path->normal = normal;
        path->is_first = false;
    }
}

static bool advance(const Scene* scene, Path* path, Sampler* sampler)
{
    const Hit hit = intersect(scene, &path->ray, INFINITY, false);
    const bool is_last = path->bounce + 1 == DEPTH;
    const float3 direction = path->ray.direction;

#ifdef HAS_MEDIA
    const float free_path =
        path->media == 0
            ? INFINITY
            : -log(1 - next_1d(sampler)) / total_density(scene, path->media);

    if (free_path < hit.distance)
    {
        const float3 point = path->ray.origin + direction * free_path;
        const float3 color = medium_color(scene, path->media, point, sampler);
        describe(path, color, -direction);
        path->throughput *= color;

#if LIGHT_COUNT > 0
        float3 to_light;
        float3 radiance;
        float distance;
        float density;

        if (!is_last &&
            sample_light(scene, point, sampler, &to_light, &distance, &radiance, &density))
        {
            const float seen = visibility(scene, (Ray){point, to_light}, distance, path->media);
            path->radiance += path->throughput * radiance *
                              (seen * UNIFORM_DENSITY * balance(density, UNIFORM_DENSITY) / density);
        }
#endif

        const float2 random = next_2d(sampler);
        const float z = 1 - 2 * random.x;
        const float radius = sqrt(max(0.0f, 1 - z * z));
        const float angle = 2 * PI * random.y;
        path->ray =
            (Ray){point, (float3)(radius * cos(angle), radius * sin(angle), z)};
        path->density = UNIFORM_DENSITY;
        path->is_exact = false;
    }
    else
#endif
    {
        if (isinf(hit.distance))
        {
            float density;
            const float3 color = environment_light(scene, direction, &density);
            const float weight = path->is_exact ? 1 : balance(path->density, density);
            describe(path, min(color, 1.0f), (float3)(0));
            path->radiance += path->throughput * color * weight;
            return false;
        }

        const Surface surface = surface_at(scene, &path->ray, &hit);
        const __global Material* material = &scene->materials[surface.material];

        if (material->kind == BOUNDARY)
        {
            path->media = across(&surface, direction, path->media);
            path->ray.origin =
                offset_point(surface.point, surface.outward, direction, surface.reach);
            return true;
        }

        const float3 color = texture_color(
            scene,
            material->texture,
            surface.uv,
            offset_point(surface.point, surface.outward, -surface.outward, surface.reach * 10)
        );

        if (material->kind == LIGHT)
        {
            const float3 emitted = surface.is_front ? color * material->intensity : (float3)(0);
            const float weight =
                path->is_exact
                    ? 1
                    : balance(
                          path->density,
                          light_density(scene, path->ray.origin, direction, &surface)
                      );
            describe(path, min(emitted, 1.0f), surface.shading.normal);
            path->radiance += path->throughput * emitted * weight;
            return false;
        }

        const Bsdf bsdf = {
            material->kind,
            color,
            square(material->roughness),
            surface.is_front || material->kind != GLASS ? 1 / material->refractive_index
                                                        : material->refractive_index,
        };
        const float3 out = to_local(&surface.shading, -direction);
        describe(
            path, material->kind == GLASS ? (float3)(1) : color, surface.shading.normal
        );

#if LIGHT_COUNT > 0
        float3 to_light;
        float3 radiance;
        float distance;
        float density;

        if (!is_exact(&bsdf) && !is_last &&
            sample_light(scene, surface.point, sampler, &to_light, &distance, &radiance, &density) &&
            (dot(to_light, surface.outward) < 0) != surface.is_front)
        {
            float reflected_density;
            const float3 reflected = evaluate_bsdf(
                &bsdf, out, to_local(&surface.shading, to_light), &reflected_density
            );

            if (reflected_density > 0)
            {
                const Ray shadow = {
                    offset_point(surface.point, surface.outward, to_light, surface.reach), to_light
                };
                const float seen = visibility(scene, shadow, distance, path->media);
                path->radiance += path->throughput * radiance * reflected *
                                  (seen * balance(density, reflected_density) / density);
            }
        }
#endif

        float3 in;
        float3 weight;
        float in_density;

        if (!sample_bsdf(&bsdf, out, sampler, &in, &weight, &in_density))
        {
            return false;
        }

        const float3 next = normalize(to_world(&surface.shading, in));
        const bool is_transmitted = in.z < 0;

        if (is_transmitted != ((dot(next, surface.outward) < 0) == surface.is_front))
        {
            return false;
        }

        if (is_transmitted)
        {
            path->media = across(&surface, next, path->media);
        }

        path->throughput *= weight;
        path->ray =
            (Ray){offset_point(surface.point, surface.outward, next, surface.reach), next};
        path->density = in_density;
        path->is_exact = is_exact(&bsdf);
    }

    if (++path->bounce > ROULETTE_PATIENCE)
    {
        const float chance = min(largest(path->throughput), 0.95f);

        if (next_independent(sampler) >= chance)
        {
            return false;
        }

        path->throughput /= chance;
    }

    return path->bounce < DEPTH;
}

static Path start_path(
    const __global Camera* camera, uint media, float2 corner, Sampler* sampler
)
{
    const float2 pixel = corner + next_2d(sampler);
    const float2 lens = next_2d(sampler);
    const float radius = sqrt(lens.x);
    const float angle = 2 * PI * lens.y;
    const float3 shift = UNPACK(camera->lens_x) * (radius * cos(angle)) +
                         UNPACK(camera->lens_y) * (radius * sin(angle));

    Path path;
    path.ray.origin = UNPACK(camera->origin) + shift;
    path.ray.direction = normalize(
        UNPACK(camera->corner) + UNPACK(camera->step_x) * pixel.x +
        UNPACK(camera->step_y) * pixel.y - shift
    );
    path.throughput = (float3)(1);
    path.radiance = (float3)(0);
    path.albedo = (float3)(0);
    path.normal = (float3)(0);
    path.density = 0;
    path.media = media;
    path.bounce = 0;
    path.is_exact = true;
    path.is_first = true;
    return path;
}

__kernel __attribute__((reqd_work_group_size(GROUP_SIZE, 1, 1))) void render(
    const __global Node* nodes, const __global Facet* facets, const __global uint* order,
    const __global Attributes* attributes, const __global Shape* shapes,
    const __global Material* materials, const __global Texture* textures,
    const __global Medium* media, const __global Light* lights,
    const __global AliasEntry* light_choice, const __global AliasEntry* environment_choice,
    const __global Packed* environment, const __global ImageInfo* images,
    const __global uchar4* texels, const __global NoiseTable* noise_table,
    const __global Camera* camera, const __global uint* tiles, __global float4* film_color,
    __global float4* film_even, __global float4* film_albedo, __global float4* film_normal,
    int width, int height, uint camera_media, uint first_sample, uint sample_count
)
{
#ifdef STACK_SIZE
    __local uint stacks[GROUP_SIZE * STACK_SIZE];
#endif

    const Scene scene = {
        nodes,        facets, order,        attributes,         shapes,      materials,
        textures,     media,  lights,       light_choice,       environment_choice,
        environment,  images, texels,       noise_table,
#ifdef STACK_SIZE
        stacks + get_local_id(0) * STACK_SIZE,
#endif
    };

    // * two 8x8 blocks per row of a tile, so a work group covers a square.
    const uint item = get_global_id(0);
    const uint tile = tiles[get_global_id(1)];
    const int columns = (width + TILE_SIZE - 1) / TILE_SIZE;
    const int x = (tile % columns) * TILE_SIZE + ((item & 7) | ((item >> 3) & 8));
    const int y = (tile / columns) * TILE_SIZE + (((item >> 3) & 7) | ((item >> 4) & 8));

    if (x >= width || y >= height)
    {
        return;
    }

    const uint pixel = y * width + x;
    const float2 corner = (float2)(x, y);
    float4 color = 0;
    float4 even = 0;
    float4 albedo = 0;
    float4 normal = 0;

    uint sample = first_sample;
    const uint end = first_sample + sample_count;
    Sampler sampler = {mix_bits(pixel + 1), reverse_bits(sample), 0};
    Path path = start_path(camera, camera_media, corner, &sampler);

    while (true)
    {
        if (advance(&scene, &path, &sampler))
        {
            continue;
        }

        if (all(isfinite(path.radiance)))
        {
            color += (float4)(path.radiance, 1);
            albedo += (float4)(path.albedo, 1);
            normal += (float4)(path.normal, 1);
            even += sample % 2 == 0 ? (float4)(path.radiance, 1) : (float4)(0);
        }

        if (++sample == end)
        {
            break;
        }

        sampler = (Sampler){mix_bits(pixel + 1), reverse_bits(sample), 0};
        path = start_path(camera, camera_media, corner, &sampler);
    }

    film_color[pixel] += color;
    film_even[pixel] += even;
    film_albedo[pixel] += albedo;
    film_normal[pixel] += normal;
}
