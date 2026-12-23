typedef struct
{
    Ray ray;
    float3 throughput;
    float3 radiance;
    float3 albedo;
    float3 normal;
    float distance;
    float density;
    float wavelength;
    uint media;
    int bounce;
    bool is_exact;
    bool is_first;
    bool has_landed;

    // ! trace_caustics gives this share of the lamps seen through glass or mirrors.
    float3 lamp_share;
} Path;

static void describe(Path* path, float3 albedo, float3 normal, float distance)
{
    if (path->is_first)
    {
        path->albedo = albedo;
        path->normal = normal;
        path->distance = distance > 0 ? path->distance + distance : 0;
        path->is_first = false;
    }
}

static float3 exact_weight(const Path* path, bool is_sampled_light)
{
    return is_sampled_light ? 1 - path->lamp_share : (float3)(1);
}

static bool survives(float3* throughput, Sampler* sampler)
{
    const float chance = min(largest(*throughput), 0.95f);

    if (next_independent(sampler) >= chance)
    {
        return false;
    }

    *throughput /= chance;
    return true;
}

#ifdef HAS_MEDIA
static void describe_behind(const Scene* scene, Path* path, const Hit* hit, float3 fog)
{
    if (isinf(hit->distance))
    {
        float density;
        const float3 color =
            environment_light(scene, path->ray.origin, path->ray.direction, &density);
        describe(path, min(color, 1.0f), (float3)(0), 0);
        return;
    }

    const Surface surface = surface_at(scene, &path->ray, hit);
    const uint kind = scene->materials[surface.material].kind;

    if (kind == BOUNDARY)
    {
        describe(path, fog, (float3)(0), hit->distance);
        return;
    }

    const float3 color = kind == GLASS ? (float3)(1) : surface_color(scene, &surface);
    describe(path, color, surface.shading.normal, hit->distance);
}
#endif

#ifdef TARGET_COUNT
#define GRID_PARAMETER const LightGrid* grid,
#define GRID_ARGUMENT &grid,
#else
#define GRID_PARAMETER
#define GRID_ARGUMENT
#endif

static bool advance(const Scene* scene, GRID_PARAMETER Path* path, Sampler* sampler)
{
    const Hit hit = intersect(scene, &path->ray, INFINITY, false);
    const bool is_last = path->bounce + 1 == DEPTH;
    const float3 direction = path->ray.direction;

#ifdef HAS_MEDIA
    const float free_path =
        path->media == 0 ? INFINITY : medium_distance(scene, path->media, sampler);

    if (path->media != 0)
    {
        path->throughput *= clearness(scene, path->media, min(free_path, hit.distance));
    }

    if (free_path < hit.distance)
    {
        const float3 point = path->ray.origin + direction * free_path;
        const __global Medium* medium = pick_medium(scene, path->media, sampler);
        const float3 color = texture_color(scene, medium->texture, (float2)(0), point);

        if (path->is_first)
        {
            describe_behind(scene, path, &hit, color);
        }

        path->throughput *= color;

#ifdef TARGET_COUNT
        if (!path->has_landed && path->bounce == 0)
        {
            path->lamp_share = 1;
        }
        else if (!path->has_landed && !is_last && medium->forward == 0)
        {
            path->lamp_share = 1;
            path->radiance +=
                path->throughput * light_in_fog(grid, point, sampler) * scatter_density(0, 0);
        }

        path->has_landed = true;
#endif

#if LIGHT_COUNT > 0
        float3 to_light;
        float3 radiance;
        float distance;
        float density;

        if (!is_last &&
            sample_light(scene, point, sampler, &to_light, &distance, &radiance, &density))
        {
            const float3 seen = visibility(scene, (Ray){point, to_light}, distance, path->media);
            const float scattered = scatter_density(dot(direction, to_light), medium->forward);
            path->radiance += path->throughput * radiance * seen *
                              (scattered * balance(density, scattered) / density);
        }
#endif

        const float3 next = scatter(direction, medium->forward, next_2d(sampler));
        path->ray = (Ray){point, next};
        path->density = scatter_density(dot(direction, next), medium->forward);
        path->is_exact = false;
    }
    else
#endif
    {
        if (isinf(hit.distance))
        {
            float density;
            const float3 color = environment_light(scene, path->ray.origin, direction, &density);
            const float3 weight =
                path->is_exact ? exact_weight(path, HAS_IMAGE_LIGHT)
                               : (float3)(balance(path->density, density));
            describe(path, min(color, 1.0f), (float3)(0), 0);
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
            path->distance += path->is_first ? hit.distance : 0;
            return true;
        }

        if (material->kind == LIGHT)
        {
            const float3 emitted = surface.is_front
                                       ? surface_color(scene, &surface) * material->intensity
                                       : (float3)(0);
            const float3 weight =
                path->is_exact
                    ? exact_weight(path, surface.light != NONE)
                    : (float3)(balance(
                          path->density,
                          light_density(scene, path->ray.origin, direction, &surface)
                      ));
            describe(path, min(emitted, 1.0f), surface.shading.normal, hit.distance);
            path->radiance += path->throughput * emitted * weight;
            return false;
        }

        float wavelength = path->wavelength;
        const Bsdf bsdf = bsdf_at(scene, &surface, &wavelength, sampler);
        const float3 out = to_local(&surface.shading, -direction);
        describe(
            path,
            bsdf.kind == GLASS ? (float3)(1) : bsdf.color,
            surface.shading.normal,
            hit.distance
        );
        const bool is_left_to_lamps = largest(path->lamp_share) > 0 && is_focusing(&bsdf);

#if LIGHT_COUNT > 0
        float3 to_light;
        float3 radiance;
        float distance;
        float density;

        if (!is_exact(&bsdf) && !is_last && !is_left_to_lamps &&
            sample_light(scene, surface.point, sampler, &to_light, &distance, &radiance, &density))
        {
            const float3 in = to_local(&surface.shading, to_light);
            const bool is_transmitted = (dot(to_light, surface.outward) < 0) == surface.is_front;
            float reflected_density;
            const float3 reflected = evaluate_bsdf(&bsdf, out, in, &reflected_density);

            if (reflected_density > 0 && is_transmitted == (in.z < 0))
            {
                const uint media =
                    is_transmitted ? across(&surface, to_light, path->media) : path->media;
                const Ray shadow = {
                    offset_point(surface.point, surface.outward, to_light, surface.reach), to_light
                };
                const float3 seen =
                    HAS_IMAGE_LIGHT && isinf(distance)
                        ? visibility(scene, shadow, distance, media)
                        : visibility_between(
                              scene, shadow.origin, surface.point + to_light * distance, media
                          );
                path->radiance += path->throughput * radiance * reflected * seen *
                                  (balance(density, reflected_density) / density);
            }
        }
#endif

#ifdef TARGET_COUNT
        const bool is_landing = !path->has_landed && !is_focusing(&bsdf);
        const bool is_in_grid = is_landing && path->bounce > 0 && has_base(&bsdf);
        path->has_landed |= is_landing;

        if (is_in_grid && !is_last)
        {
            path->radiance +=
                path->throughput * leaving_base(&bsdf, out) *
                light_on_surface(
                    grid,
                    surface.point,
                    surface.is_front ? surface.outward : -surface.outward,
                    sampler
                );
        }
#endif

        float3 in;
        float3 weight;
        float in_density;

        if (!sample_bsdf(&bsdf, out, sampler, &in, &weight, &in_density))
        {
            return false;
        }

#ifdef TARGET_COUNT
        if (is_landing && (path->bounce == 0 || is_in_grid))
        {
            path->lamp_share = 1 - (is_in_grid ? coat_share_of(&bsdf, bsdf.color, out, in)
                                               : (float3)(sharp_coat_share_of(&bsdf, out, in)));
        }
#endif

        const float3 next = normalize(to_world(&surface.shading, in));
        const bool is_transmitted = in.z < 0;

        if (is_transmitted != ((dot(next, surface.outward) < 0) == surface.is_front))
        {
            return false;
        }

        if (is_transmitted)
        {
            path->wavelength = wavelength;
            path->media = across(&surface, next, path->media);
        }

        path->throughput *= weight;
        path->ray =
            (Ray){offset_point(surface.point, surface.outward, next, surface.reach), next};
        path->density = in_density;
        path->is_exact = is_exact(&bsdf) || is_left_to_lamps;
    }

    return ++path->bounce < DEPTH &&
           (path->bounce <= ROULETTE_PATIENCE || survives(&path->throughput, sampler));
}

static float3 shift_on_lens(const __global Camera* camera, float2 random)
{
    const float radius = sqrt(random.x);
    const float angle = 2 * PI * random.y;
    float2 position = (float2)(cos(angle), sin(angle));

    if (camera->blades > 0)
    {
        const float turn = 2 * PI / camera->blades;
        const float side = floor(random.y * camera->blades);
        const float2 from = (float2)(cos(side * turn), sin(side * turn));
        const float2 to = (float2)(cos((side + 1) * turn), sin((side + 1) * turn));
        position = mix(from, to, random.y * camera->blades - side);
    }

    return (UNPACK(camera->lens_x) * position.x + UNPACK(camera->lens_y) * position.y) * radius;
}

static Path start_path(
    const __global Camera* camera, uint media, float2 corner, Sampler* sampler
)
{
    const float2 pixel = corner + next_2d(sampler);
    const float2 lens = next_2d(sampler);
    const float3 shift = shift_on_lens(camera, lens);

    Path path;
    const float3 to_focus = UNPACK(camera->corner) + UNPACK(camera->step_x) * pixel.x +
                            UNPACK(camera->step_y) * pixel.y - shift;

    path.ray.origin = UNPACK(camera->origin) + shift + to_focus * camera->cut_share;
    path.ray.direction = normalize(to_focus);
    path.throughput = (float3)(1);
    path.radiance = (float3)(0);
    path.albedo = (float3)(0);
    path.normal = (float3)(0);
    path.distance = 0;
    path.density = 0;
    path.wavelength = -1;
    path.media = media;
    path.bounce = 0;
    path.is_exact = true;
    path.is_first = true;
    path.has_landed = false;
    path.lamp_share = (float3)(0);
    return path;
}

__kernel __attribute__((reqd_work_group_size(GROUP_SIZE, 1, 1))) void render(
    SCENE_ARGUMENTS,
    const __global Camera* camera, const __global uint* tiles, __global float4* film_color,
    __global float4* film_even, __global float4* film_albedo, __global float4* film_normal,
    int width, int height, uint camera_media,
#ifdef TARGET_COUNT
    __global uint* grid_cells, uint grid_mask, float pixel_angle, float grid_scale,
#endif
    uint first_sample, uint sample_count
)
{
#ifdef STACK_SIZE
    __local uint stacks[GROUP_SIZE * STACK_SIZE];
#endif

    const Scene scene = SCENE_FROM_ARGUMENTS;

#ifdef TARGET_COUNT
    const LightGrid grid = {
        grid_cells, grid_mask, UNPACK(camera->origin), pixel_angle, grid_scale
    };
#endif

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
        if (advance(&scene, GRID_ARGUMENT &path, &sampler))
        {
            continue;
        }

        if (all(isfinite(path.radiance)))
        {
            color += (float4)(path.radiance, 1);
            albedo += (float4)(path.albedo, 1);
            normal += (float4)(path.normal, path.distance);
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
