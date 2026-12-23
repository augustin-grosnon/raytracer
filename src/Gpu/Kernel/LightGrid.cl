#ifdef TARGET_COUNT
#define GRID_PROBES 8
#define GRID_DEPTH 16.0f
#define FOG_SIDE 6
#define FOG_LEVELS 1
#define COARSE_LEVELS 3
#define COARSE_SHARE 4

typedef struct
{
    __global uint* cells;
    uint mask;
    float3 eye;
    float pixel_angle;
    float scale;
} LightGrid;

typedef struct
{
    int level;
    float size;
    float share;
} GridLevel;

static void add_atomically(volatile __global uint* target, float value)
{
    uint expected = *target;

    while (true)
    {
        const uint found =
            atomic_cmpxchg(target, expected, as_uint(as_float(expected) + value));

        if (found == expected)
        {
            return;
        }

        expected = found;
    }
}

static GridLevel grid_level(const LightGrid* grid, float3 point, float random)
{
    const float exact = log2(max(length(point - grid->eye) * grid->pixel_angle, 1e-6f));
    const float below = floor(exact);
    const float part = exact - below;
    const bool is_above = random < part;
    const int level = (int)below + (is_above ? 1 : 0);
    return (GridLevel){level, ldexp(1.0f, level), is_above ? part : 1 - part};
}

static uint grid_side(float3 normal, float3* cell, float* slope)
{
    const float3 sizes = fabs(normal);

    if (sizes.x > sizes.y && sizes.x > sizes.z)
    {
        *cell = (float3)(GRID_DEPTH, 1, 1);
        *slope = sizes.x;
        return normal.x > 0 ? 0 : 1;
    }

    if (sizes.y > sizes.z)
    {
        *cell = (float3)(1, GRID_DEPTH, 1);
        *slope = sizes.y;
        return normal.y > 0 ? 2 : 3;
    }

    *cell = (float3)(1, 1, GRID_DEPTH);
    *slope = sizes.z;
    return normal.z > 0 ? 4 : 5;
}

static uint grid_hash(float3 point, float3 size, int level, uint side)
{
    // ! without a shift, a floor at a round height would sit on the limit between two cells.
    const int3 place = convert_int3(floor(point / size + 0.381966f));
    uint hash = mix_bits((uint)(level + 64) * 8 + side + 1);
    hash = mix_bits(combine_bits(hash, as_uint(place.x)));
    hash = mix_bits(combine_bits(hash, as_uint(place.y)));
    return mix_bits(combine_bits(hash, as_uint(place.z)));
}

// ! the coarse part has only the light without room in the fine part, so reads add both.
static uint grid_place(const LightGrid* grid, uint hash, uint probe, bool is_coarse)
{
    const uint start = mix_bits(hash) + probe;
    const uint coarse_mask = (grid->mask + 1) / COARSE_SHARE - 1;
    return is_coarse ? grid->mask + 1 + (start & coarse_mask) : start & grid->mask;
}

static bool add_to_grid(const LightGrid* grid, uint hash, float3 light, bool is_coarse)
{
    if (!all(isfinite(light)))
    {
        return true;
    }

    const uint key = hash | 1;

    for (uint probe = 0; probe < GRID_PROBES; ++probe)
    {
        volatile __global uint* cell = grid->cells + grid_place(grid, hash, probe, is_coarse) * 4;
        const uint found = atomic_cmpxchg(cell, 0, key);

        if (found == 0 || found == key)
        {
            add_atomically(cell + 1, light.x);
            add_atomically(cell + 2, light.y);
            add_atomically(cell + 3, light.z);
            return true;
        }
    }

    return false;
}

static float3 find_in_grid(const LightGrid* grid, uint hash, bool is_coarse)
{
    const uint key = hash | 1;

    for (uint probe = 0; probe < GRID_PROBES; ++probe)
    {
        const uint4 cell = vload4(grid_place(grid, hash, probe, is_coarse), grid->cells);

        if (cell.x == key)
        {
            return as_float3(cell.yzw) * grid->scale;
        }

        if (cell.x == 0)
        {
            break;
        }
    }

    return (float3)(0);
}

static void add_to_surface(
    const LightGrid* grid, float3 point, float3 normal, float3 light, Sampler* sampler
)
{
    const GridLevel level = grid_level(grid, point, next_independent(sampler));
    float3 cell;
    float slope;
    const uint side = grid_side(normal, &cell, &slope);

    for (int coarse = 0; coarse < 2; ++coarse)
    {
        const float size = ldexp(level.size, coarse * COARSE_LEVELS);
        const uint hash = grid_hash(point, cell * size, level.level, side);
        const float3 added = light * (slope / (square(size) * level.share));

        if (add_to_grid(grid, hash, added, coarse == 1))
        {
            return;
        }
    }
}

static float3 light_on_surface(
    const LightGrid* grid, float3 point, float3 normal, Sampler* sampler
)
{
    const GridLevel level = grid_level(grid, point, next_independent(sampler));
    float3 cell;
    float slope;
    const uint side = grid_side(normal, &cell, &slope);
    const float a = next_independent(sampler) - 0.5f;
    const float b = next_independent(sampler) - 0.5f;
    const float3 shift = cell.x > 1   ? (float3)(0, a, b)
                         : cell.y > 1 ? (float3)(a, 0, b)
                                      : (float3)(a, b, 0);
    float3 light = (float3)(0);

    for (int coarse = 0; coarse < 2; ++coarse)
    {
        const float size = ldexp(level.size, coarse * COARSE_LEVELS);
        const uint hash = grid_hash(point + shift * size, cell * size, level.level, side);
        light += find_in_grid(grid, hash, coarse == 1);
    }

    return light;
}

#ifdef HAS_MEDIA
static void add_to_fog(const LightGrid* grid, float3 point, float3 light, Sampler* sampler)
{
    const GridLevel level = grid_level(grid, point, next_independent(sampler));

    for (int coarse = 0; coarse < 2; ++coarse)
    {
        const float size = ldexp(level.size, FOG_LEVELS + coarse * COARSE_LEVELS);
        const uint hash = grid_hash(point, (float3)(size), level.level, FOG_SIDE);
        const float3 added = light / (size * size * size * level.share);

        if (add_to_grid(grid, hash, added, coarse == 1))
        {
            return;
        }
    }
}

static float3 light_in_fog(const LightGrid* grid, float3 point, Sampler* sampler)
{
    const GridLevel level = grid_level(grid, point, next_independent(sampler));
    const float x = next_independent(sampler) - 0.5f;
    const float y = next_independent(sampler) - 0.5f;
    const float z = next_independent(sampler) - 0.5f;
    float3 light = (float3)(0);

    for (int coarse = 0; coarse < 2; ++coarse)
    {
        const float size = ldexp(level.size, FOG_LEVELS + coarse * COARSE_LEVELS);
        const float3 place = point + (float3)(x, y, z) * size;
        const uint hash = grid_hash(place, (float3)(size), level.level, FOG_SIDE);
        light += find_in_grid(grid, hash, coarse == 1);
    }

    return light;
}
#endif
#endif
