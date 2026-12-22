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

        const float reach = to_middle * (1 - height) -
                            sqrt(max(0.0f, radius_squared - distance_squared * sine_squared));
        *distance = max(0.0f, reach - light->radius * SPHERE_LIGHT_MARGIN);

        const __global Shape* shape = &scene->shapes[light->primitive];
        const __global Material* material = &scene->materials[shape->material];
        const float3 point = from + *direction * reach;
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
