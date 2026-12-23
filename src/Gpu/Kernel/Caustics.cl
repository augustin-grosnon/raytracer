#ifdef TARGET_COUNT
static float target_cap(const __global CausticTarget* target, float3 from)
{
    const float3 offset = UNPACK(target->center) - from;
    const float sine_squared = square(target->radius) / dot(offset, offset);
    return sine_squared < 1 ? cap_height(sine_squared) : 2;
}

static float3 direction_to_target(const __global CausticTarget* target, float3 from, float2 random)
{
    const float cosine = 1 - random.x * target_cap(target, from);
    const float sine = sqrt(max(0.0f, 1 - cosine * cosine));
    const float angle = 2 * PI * random.y;
    const Basis basis = basis_around(normalize(UNPACK(target->center) - from));
    return to_world(&basis, (float3)(sine * cos(angle), sine * sin(angle), cosine));
}

static float density_to_target(const __global CausticTarget* target, float3 from, float3 direction)
{
    const float cap = target_cap(target, from);
    const float cosine = dot(direction, normalize(UNPACK(target->center) - from));
    return cosine >= 1 - cap - 1e-6f ? 1 / (2 * PI * cap) : 0;
}

#ifdef HAS_SHAPES
static float facing_part(
    const __global Light* light, const __global CausticTarget* target, float3* middle
)
{
    const float3 offset = UNPACK(target->center) - UNPACK(light->center);
    const float gap = max(length(offset), 1e-6f * light->radius);
    *middle = dot(offset, offset) > 0 ? normalize(offset) : (float3)(0, 1, 0);
    return clamp((light->radius - target->radius) / gap, -1.0f, 1.0f);
}
#endif

static bool emit(
    const Scene* scene, const __global CausticTarget* targets, const __global Light* light,
    const __global CausticTarget* aimed, Sampler* sampler, Ray* ray, float3* flux
)
{
    float density = 0;

    if (light->kind == FACET_LIGHT)
    {
        float3 color;
        const float3 point = facet_light_point(scene, light, next_2d(sampler), &color);
        const float3 direction = direction_to_target(aimed, point, next_2d(sampler));
        const float3 normal = UNPACK(light->normal);
        const float cosine = dot(direction, normal);

        for (uint index = 0; index < TARGET_COUNT; ++index)
        {
            density += density_to_target(&targets[index], point, direction);
        }

        *ray = (Ray){offset_point(point, normal, direction, largest_magnitude(point)), direction};
        *flux = color * (cosine * light->area / density);
        return cosine > 0;
    }

#ifdef HAS_SHAPES
    if (light->kind == SPHERE_LIGHT)
    {
        const float3 center = UNPACK(light->center);
        const float2 random = next_2d(sampler);
        float3 middle;
        const float facing = 1 - random.x * (1 - facing_part(light, aimed, &middle));
        const float sine = sqrt(max(0.0f, 1 - facing * facing));
        const float angle = 2 * PI * random.y;
        const Basis basis = basis_around(middle);
        const float3 outward =
            to_world(&basis, (float3)(sine * cos(angle), sine * sin(angle), facing));
        const float3 point = center + outward * light->radius;
        const float3 direction = direction_to_target(aimed, point, next_2d(sampler));
        const float cosine = dot(direction, outward);

        for (uint index = 0; index < TARGET_COUNT; ++index)
        {
            const float edge = facing_part(light, &targets[index], &middle);

            if (dot(outward, middle) >= edge - 1e-6f)
            {
                density += density_to_target(&targets[index], point, direction) * 2 / (1 - edge);
            }
        }

        *ray = (Ray){
            offset_point(point, outward, direction, max(largest_magnitude(point), light->radius)),
            direction,
        };
        *flux = sphere_light_color(scene, light, point) * (cosine * light->area / density);
        return cosine > 0;
    }
#endif

#ifdef HAS_ENVIRONMENT_IMAGE
    float3 to_light;
    float3 radiance;
    const float light_density = sample_environment(scene, sampler, &to_light, &radiance);
    const float2 random = next_2d(sampler);
    const float radius = sqrt(random.x) * aimed->radius;
    const float angle = 2 * PI * random.y;
    const Basis basis = basis_around(to_light);
    const float3 middle = UNPACK(aimed->center) +
                          to_world(&basis, (float3)(radius * cos(angle), radius * sin(angle), 0));

    for (uint index = 0; index < TARGET_COUNT; ++index)
    {
        const float3 offset = UNPACK(targets[index].center) - middle;
        const float radius_squared = square(targets[index].radius);

        if (dot(offset, offset) - square(dot(offset, to_light)) <= radius_squared * 1.0001f)
        {
            density += 1 / (PI * radius_squared);
        }
    }

    *ray = (Ray){middle + to_light * SCENE_REACH, -to_light};
    *flux = radiance / (light_density * density);
    return true;
#else
    return false;
#endif
}

static bool find_pixel(
    const __global Camera* camera, float3 point, float2 lens, int width, int height,
    float3* origin, uint* pixel, float* weight
)
{
    const float3 shift = shift_on_lens(camera, lens);
    const float3 step_x = UNPACK(camera->step_x);
    const float3 step_y = UNPACK(camera->step_y);
    const float3 corner = UNPACK(camera->corner);
    const float3 forward = normalize(cross(step_x, step_y));
    *origin = UNPACK(camera->origin) + shift;

    const float3 offset = point - *origin;
    const float depth = dot(offset, forward);
    const float focus = dot(corner, forward);
    const float cut = camera->cut_share * focus;
    const float3 on_plane = offset * (focus / depth) - corner + shift;
    const float x = dot(on_plane, step_x) / dot(step_x, step_x);
    const float y = dot(on_plane, step_y) / dot(step_y, step_y);

    if (!(depth > cut && x >= 0 && y >= 0 && x < width && y < height))
    {
        return false;
    }

    *origin += offset * (cut / depth);
    *pixel = (uint)y * width + (uint)x;
    *weight = square(focus) * length(offset) /
              (length(step_x) * length(step_y) * depth * depth * depth);
    return true;
}

__kernel __attribute__((reqd_work_group_size(GROUP_SIZE, 1, 1))) void trace_caustics(
    SCENE_ARGUMENTS, const __global CausticTarget* targets, const __global Camera* camera,
    const __global uint* tiles, __global uint* film_even, __global uint* film_odd, int width,
    int height, __global uint* grid_cells, uint grid_mask, float pixel_angle, uint first_shot,
    uint shot_count
)
{
#ifdef STACK_SIZE
    __local uint stacks[GROUP_SIZE * STACK_SIZE];
#endif
    const Scene scene = SCENE_FROM_ARGUMENTS;
    const LightGrid grid = {
        grid_cells, grid_mask, UNPACK(camera->origin), pixel_angle, 1
    };
    const uint seed =
        mix_bits(~(tiles[get_global_id(1)] * TILE_SIZE * TILE_SIZE + (uint)get_global_id(0)) + 1);

    uint shot = first_shot;
    bool is_started = false;
    bool is_focused = false;
    Sampler sampler;
    Ray ray;
    float3 flux;
    float3 throughput;
    float wavelength = -1;
    uint media = 0;
    int bounce = 0;

    while (true)
    {
        if (!is_started)
        {
            if (shot == first_shot + shot_count)
            {
                return;
            }

            sampler = (Sampler){seed, reverse_bits(shot++), 0};

            const uint choice =
                LIGHT_COUNT == 1 ? 0 : pick(scene.light_choice, LIGHT_COUNT, next_1d(&sampler));
            const __global Light* light = &scene.lights[choice];
            const uint aimed =
                min((uint)(next_1d(&sampler) * TARGET_COUNT), (uint)(TARGET_COUNT - 1));

            if (!emit(&scene, targets, light, &targets[aimed], &sampler, &ray, &flux))
            {
                continue;
            }

            flux *= TARGET_COUNT / light->probability;
            throughput = (float3)(1);
            media = light->media;
            wavelength = -1;
            bounce = 0;
            is_focused = false;
            is_started = true;
        }

        is_started = false;

        const Hit hit = intersect(&scene, &ray, INFINITY, false);
        float3 point;
        float3 toward;
        Surface surface;
        Bsdf bsdf;
        float arrival;
        bool is_rough = true;
        bool is_fog = false;
        float split = wavelength;

#ifdef HAS_MEDIA
        const float free_path =
            media == 0 ? INFINITY : medium_distance(&scene, media, &sampler);
        float forward = 0;

        if (media != 0)
        {
            throughput *= clearness(&scene, media, min(free_path, hit.distance));
        }

        if (free_path < hit.distance)
        {
            is_fog = true;
            point = ray.origin + ray.direction * free_path;
            const __global Medium* medium = pick_medium(&scene, media, &sampler);
            forward = medium->forward;

            if (is_focused)
            {
                add_to_fog(
                    &grid, point, flux * throughput / total_density(&scene, media), &sampler
                );
            }

            throughput *= texture_color(&scene, medium->texture, (float2)(0), point);
        }
        else
#endif
        {
            if (isinf(hit.distance))
            {
                continue;
            }

            surface = surface_at(&scene, &ray, &hit);
            point = surface.point;
            const __global Material* material = &scene.materials[surface.material];

            if (material->kind == BOUNDARY)
            {
                media = across(&surface, ray.direction, media);
                ray.origin =
                    offset_point(point, surface.outward, ray.direction, surface.reach);
                is_started = true;
                continue;
            }

            if (material->kind == LIGHT)
            {
                continue;
            }

            bsdf = bsdf_at(&scene, &surface, &split, &sampler);
            is_rough = !is_focusing(&bsdf);
            toward = to_local(&surface.shading, -ray.direction);
            arrival = fabs(dot(ray.direction, surface.outward));
        }

        if (is_rough && !is_focused)
        {
            continue;
        }

        is_focused = true;

        if (is_rough && !is_fog && has_base(&bsdf) && toward.z > 0)
        {
            add_to_surface(
                &grid,
                point,
                surface.is_front ? surface.outward : -surface.outward,
                flux * throughput * (entering_base(&bsdf, toward) * toward.z / arrival),
                &sampler
            );
        }

        if (is_rough)
        {
            float3 origin;
            uint pixel;
            float share;

            if (find_pixel(
                    camera, point, next_2d(&sampler), width, height, &origin, &pixel, &share
                ))
            {
                const float3 direction = normalize(origin - point);
                float3 start = point;
                float3 reflected = (float3)(0);
                uint around = media;

                if (!is_fog)
                {
                    float density;
                    const float departure = dot(direction, surface.outward);
                    const bool is_transmitted = (departure < 0) == surface.is_front;
                    float3 out = to_local(&surface.shading, direction);
                    float3 in = toward;
                    Bsdf seen_bsdf = bsdf;
                    start = offset_point(point, surface.outward, direction, surface.reach);

                    if (is_transmitted == (out.z < 0))
                    {
                        if (is_transmitted)
                        {
                            out = -out;
                            in = -in;
                            seen_bsdf.is_inside = !bsdf.is_inside;
                            seen_bsdf.viewer_index = bsdf.viewer_index / bsdf.ratio;
                            seen_bsdf.ratio = 1 / bsdf.ratio;
                            around = across(&surface, direction, media);
                        }

                        reflected = evaluate_bsdf(&seen_bsdf, out, in, &density) *
                                    ((1 - sharp_coat_share_of(&seen_bsdf, out, in)) *
                                     fabs(departure) / arrival);
                    }
                }
#ifdef HAS_MEDIA
                else
                {
                    reflected = (float3)(scatter_density(dot(ray.direction, direction), forward));
                }
#endif

                if (largest(reflected) > 0)
                {
                    const float3 seen = visibility_between(&scene, start, origin, around);
                    const float3 light = flux * throughput * reflected * seen * share;

                    if (largest(seen) > 0 && all(isfinite(light)))
                    {
                        __global uint* target =
                            ((shot - 1) % 2 == 0 ? film_even : film_odd) + pixel * 4;
                        add_atomically(target, light.x);
                        add_atomically(target + 1, light.y);
                        add_atomically(target + 2, light.z);
                    }
                }
            }
        }

#ifdef HAS_MEDIA
        if (is_fog)
        {
            ray = (Ray){point, scatter(ray.direction, forward, next_2d(&sampler))};
        }
        else
#endif
        {
            float3 next;
            float3 weight;
            float density;

            if (!sample_bsdf(&bsdf, toward, &sampler, &next, &weight, &density))
            {
                continue;
            }

            const float3 direction = normalize(to_world(&surface.shading, next));
            const float departure = dot(direction, surface.outward);
            const bool is_transmitted = next.z < 0;

            if (is_transmitted != ((departure < 0) == surface.is_front))
            {
                continue;
            }

            if (is_transmitted)
            {
                wavelength = split;
                flux *= crossing_gain(&bsdf);
                media = across(&surface, direction, media);
            }

            // * light and camera paths see a smoothed normal differently, from Veach 1997.
            throughput *= weight * (toward.z * fabs(departure) / (arrival * fabs(next.z)));
            ray = (Ray){offset_point(point, surface.outward, direction, surface.reach), direction};
        }

        is_started = ++bounce + 1 < DEPTH &&
                     (bounce <= ROULETTE_PATIENCE || survives(&throughput, &sampler));
    }
}
#endif
