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
            const float3 color = environment_light(scene, path->ray.origin, direction, &density);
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
