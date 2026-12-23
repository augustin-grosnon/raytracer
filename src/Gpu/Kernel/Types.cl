#define NONE (-1)

#ifdef HAS_ENVIRONMENT_IMAGE
#define HAS_IMAGE_LIGHT true
#else
#define HAS_IMAGE_LIGHT false
#endif

#define PI M_PI_F
#define UNIFORM_DENSITY (1 / (4 * PI))
#define ROULETTE_PATIENCE 3
#define SMOOTHEST_ALPHA 1e-3f
#define ROUGHEST_FOCUS 0.35f
#define SMALLEST_LIGHT_COSINE 0.1f
#define SPHERE_LIGHT_MARGIN 1e-3f
#define TILE_SIZE 16

#define LEAF_BIT (1u << 31)
#define SHAPE_BIT (1u << 30)
#define COUNT_SHIFT 27
#define INDEX_MASK ((1u << COUNT_SHIFT) - 1)

enum { SOLID, CHECKER, NOISE, TURBULENCE, MARBLE, IMAGE };
enum { DIFFUSE, METAL, GLASS, PLASTIC, VELVET, PAPER, LIGHT, BOUNDARY };
enum { TRIANGLE, QUAD };
enum { SPHERE, CYLINDER, CONE, TORUS, INFINITE_CYLINDER, INFINITE_CONE, MENGER, SIERPINSKI, TANGLECUBE, MOEBIUS };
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
    Packed color;
    float rotation;
    Packed sun_direction;
    float sun_reach;
    Packed sun_radiance;
    float sun_share;
} Surroundings;

typedef struct
{
    Packed origin, corner, step_x, step_y, lens_x, lens_y;
    uint blades;
    float cut_share;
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
    float dispersion;
    float film_thickness;
    float film_index;
    uint is_thin;
    float brushed;
    Packed strokes;
    float through;
    float clear_distance;
    float cloudiness;
    float kept_outside[8];
    float kept_inside[8];
} Material;

typedef struct
{
    float density;
    Packed absorption;
    float forward;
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
    Packed round_center;
    float round_radius;
    Transform to_world;
    Transform to_object;
    uint kind;
    float parameter;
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
    Packed normal;
    float power;
    uint media;
    uint trail;
} Light;

typedef struct
{
    Packed center;
    float radius;
    Packed axis;
    float spread_cosine;
    float power;
    uint next;
    uint count;
} LightNode;

typedef struct
{
    Packed center;
    float radius;
} CausticTarget;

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
CHECK_SIZE(LightNode);
CHECK_SIZE(CausticTarget);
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
    const __global LightNode* light_tree;
    const __global AliasEntry* leaf_choice;
    const __global AliasEntry* light_choice;
    const __global AliasEntry* environment_choice;
    const __global Packed* environment;
    const __global Surroundings* surroundings;
    const __global ImageInfo* images;
    const __global uchar4* texels;
    const __global NoiseTable* noise;
#ifdef STACK_SIZE
    __local uint* stack;
#endif
} Scene;

#define SCENE_ARGUMENTS                                                                            \
    const __global Node *nodes, const __global Facet *facets, const __global uint *order,          \
        const __global Attributes *attributes, const __global Shape *shapes,                       \
        const __global Material *materials, const __global Texture *textures,                      \
        const __global Medium *media_list, const __global Light *lights,                           \
        const __global LightNode *light_tree, const __global AliasEntry *leaf_choice,              \
        const __global AliasEntry *light_choice, const __global AliasEntry *environment_choice,    \
        const __global Packed *environment, const __global Surroundings *surroundings,             \
        const __global ImageInfo *images, const __global uchar4 *texels,                           \
        const __global NoiseTable *noise_table

#ifdef STACK_SIZE
#define OWN_STACK stacks + get_local_id(0) * STACK_SIZE,
#else
#define OWN_STACK
#endif

#define SCENE_FROM_ARGUMENTS                                                                       \
    {                                                                                              \
    nodes, facets, order, attributes, shapes, materials, textures, media_list, lights,             \
        light_tree, leaf_choice, light_choice, environment_choice, environment, surroundings,      \
        images, texels, noise_table, OWN_STACK                                                     \
    }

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
