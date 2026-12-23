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

// ! aims again from the start, which is not exactly on the surface. With the direction seen
// ! from the surface, a lamp close to it would block its own light.
static float visibility_between(const Scene* scene, float3 start, float3 target, uint media)
{
    const float3 to_target = target - start;
    const float distance = length(to_target);
    return visibility(scene, (Ray){start, to_target / distance}, distance, media);
}
