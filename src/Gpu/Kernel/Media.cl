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

static const __global Medium* pick_medium(const Scene* scene, uint media, Sampler* sampler)
{
    uint index = lowest_medium(media);

    if ((media & (media - 1)) != 0)
    {
        float remaining = next_1d(sampler) * total_density(scene, media);

        for (; media != 0; media &= media - 1)
        {
            index = lowest_medium(media);
            remaining -= scene->media[index].density;

            if (remaining < 0)
            {
                break;
            }
        }
    }

    return &scene->media[index];
}

static float medium_distance(const Scene* scene, uint media, Sampler* sampler)
{
    const float density = total_density(scene, media);
    return density > 0 ? -log(1 - next_1d(sampler)) / density : INFINITY;
}

static float3 clearness(const Scene* scene, uint media, float distance)
{
#ifndef HAS_ABSORPTION
    return (float3)(1);
#else
    float3 absorption = (float3)(0);

    for (; media != 0; media &= media - 1)
    {
        absorption += UNPACK(scene->media[lowest_medium(media)].absorption);
    }

    // ! an infinite distance times no absorption is not a number.
    return exp(-absorption * min(distance, 1e30f));
#endif
}

static float3 scatter(float3 direction, float forward, float2 random)
{
    const float z = 1 - 2 * random.x;
    const float angle = 2 * PI * random.y;

    if (forward == 0)
    {
        const float radius = sqrt(max(0.0f, 1 - z * z));
        return (float3)(radius * cos(angle), radius * sin(angle), z);
    }

    float cosine = z;

    if (fabs(forward) > 1e-3f)
    {
        const float part = (1 - square(forward)) / (1 + forward * z);
        cosine = clamp((1 + square(forward) - square(part)) / (2 * forward), -1.0f, 1.0f);
    }

    const float sine = sqrt(max(0.0f, 1 - cosine * cosine));
    const Basis basis = basis_around(direction);
    return to_world(&basis, (float3)(sine * cos(angle), sine * sin(angle), cosine));
}

static float scatter_density(float cosine, float forward)
{
    if (forward == 0)
    {
        return 1 / (4 * PI);
    }

    const float base = max(1 + square(forward) - 2 * forward * cosine, 1e-6f);
    return (1 - square(forward)) / (4 * PI * base * sqrt(base));
}
#endif

static float3 visibility(const Scene* scene, Ray ray, float distance, uint media)
{
    float remaining = distance * 0.9999f;

#ifdef HAS_MEDIA
    float3 seen = (float3)(1);

    while (true)
    {
        const Hit hit = intersect(scene, &ray, INFINITY, false);
        const float segment = min(hit.distance, remaining);

        if (media != 0)
        {
            seen *= clearness(scene, media, segment) * exp(-total_density(scene, media) * segment);
        }

        if (hit.distance >= remaining)
        {
            return seen;
        }

        const Surface surface = surface_at(scene, &ray, &hit);

        if (scene->materials[surface.material].kind != BOUNDARY)
        {
            return (float3)(0);
        }

        media = across(&surface, ray.direction, media);
        ray.origin = offset_point(surface.point, surface.outward, ray.direction, surface.reach);
        remaining -= segment;
    }
#else
    return (float3)(isinf(intersect(scene, &ray, remaining, true).distance) ? 1 : 0);
#endif
}

// ! aims again from the start, which is not exactly on the surface. With the direction seen
// ! from the surface, a lamp close to it would block its own light.
static float3 visibility_between(const Scene* scene, float3 start, float3 target, uint media)
{
    const float3 to_target = target - start;
    const float distance = length(to_target);
    return visibility(scene, (Ray){start, to_target / distance}, distance, media);
}
