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

#ifdef WEIGHS_LIGHTS
static float light_weight(const __global Light* light, float3 from)
{
    const float3 to_light = UNPACK(light->center) - from;
    const float distance_squared = dot(to_light, to_light);

    if (light->kind == SPHERE_LIGHT)
    {
        return light->power / max(distance_squared, square(light->radius));
    }

    const float height = -dot(to_light, UNPACK(light->normal));

    if (light->kind == ENVIRONMENT_LIGHT || height <= 0)
    {
        return 0;
    }

    const float cosine = max(height / sqrt(distance_squared), SMALLEST_LIGHT_COSINE);
    return light->power * cosine / max(distance_squared, light->area);
}

static float weigh_lights(const Scene* scene, float3 from, float* weights)
{
    float total = 0;

    for (uint index = 0; index < LIGHT_COUNT; ++index)
    {
        weights[index] = light_weight(&scene->lights[index], from);
        total += weights[index];
    }

#ifdef HAS_ENVIRONMENT_IMAGE
    weights[LIGHT_COUNT - 1] = total > 0 ? total : 1;
    total += weights[LIGHT_COUNT - 1];
#endif
    return total;
}
#endif

#ifdef HAS_LIGHT_TREE
static float cosine_of_gap(float cosine, float other)
{
    return cosine >= other ? 1
                           : cosine * other + sqrt(max(0.0f, 1 - cosine * cosine)) *
                                                  sqrt(max(0.0f, 1 - other * other));
}

static float node_importance(const __global LightNode* node, float3 from)
{
    const float3 offset = from - UNPACK(node->center);
    const float distance_squared = dot(offset, offset);
    const float radius_squared = square(node->radius);

    if (distance_squared <= radius_squared)
    {
        return node->power / radius_squared;
    }

    const float cosine = dot(UNPACK(node->axis), offset) / sqrt(distance_squared);
    const float outside =
        node->spread_cosine <= -1 ? 1 : cosine_of_gap(cosine, node->spread_cosine);
    const float closest = cosine_of_gap(outside, sqrt(1 - radius_squared / distance_squared));
    return node->power * max(closest, 0.0f) / distance_squared;
}

static float tree_share(const Scene* scene, float3 from)
{
    return !HAS_IMAGE_LIGHT ? 1 : node_importance(scene->light_tree, from) > 0 ? 0.5f : 0;
}

static float first_share(const Scene* scene, const __global LightNode* node, float3 from)
{
    const float first = node_importance(&scene->light_tree[node->next], from);
    const float total = first + node_importance(&scene->light_tree[node->next + 1], from);
    return total > 0 ? first / total : -1;
}

static uint choose_in_tree(const Scene* scene, float3 from, float random, float* probability)
{
    *probability = tree_share(scene, from);

    if (random >= *probability)
    {
        *probability = 1 - *probability;
        return LIGHT_COUNT - 1;
    }

    random /= *probability;
    const __global LightNode* node = scene->light_tree;

    while ((node->next & LEAF_BIT) == 0)
    {
        const float first = first_share(scene, node, from);

        if (first < 0)
        {
            return LIGHT_COUNT;
        }

        const bool is_second = random >= first;
        const float share = is_second ? 1 - first : first;
        random = min((is_second ? random - first : random) / share, 0x1.fffffep-1f);
        *probability *= share;
        node = &scene->light_tree[node->next + (is_second ? 1 : 0)];
    }

    const uint first = node->next & ~LEAF_BIT;
    const uint index = first + pick(scene->leaf_choice + first, node->count, random);
    *probability *= scene->leaf_choice[index].probability;
    return index;
}

static float probability_in_tree(const Scene* scene, uint index, float3 from)
{
    float probability = tree_share(scene, from);

    if (HAS_IMAGE_LIGHT && index == LIGHT_COUNT - 1)
    {
        return 1 - probability;
    }

    const __global LightNode* node = scene->light_tree;

    for (uint trail = scene->lights[index].trail; (node->next & LEAF_BIT) == 0; trail >>= 1)
    {
        const float first = first_share(scene, node, from);

        if (first < 0)
        {
            return 0;
        }

        probability *= (trail & 1) != 0 ? 1 - first : first;
        node = &scene->light_tree[node->next + (trail & 1)];
    }

    return probability * scene->leaf_choice[index].probability;
}
#endif

static float light_probability(const Scene* scene, uint index, float3 from)
{
#if defined(HAS_LIGHT_TREE)
    return probability_in_tree(scene, index, from);
#elif defined(WEIGHS_LIGHTS)
    float weights[LIGHT_COUNT];
    const float total = weigh_lights(scene, from, weights);
    return total > 0 ? weights[index] / total : 0;
#else
    return 1;
#endif
}

#ifdef HAS_ENVIRONMENT_IMAGE
static uint environment_texel(const Scene* scene, float3 direction)
{
    const float turn =
        atan2(-direction.z, direction.x) / (2 * PI) + 0.5f + scene->surroundings->rotation / 360;
    const float column = (turn - floor(turn)) * ENVIRONMENT_WIDTH;
    const float row = acos(clamp(direction.y, -1.0f, 1.0f)) / PI * ENVIRONMENT_HEIGHT;

    return min((int)row, ENVIRONMENT_HEIGHT - 1) * ENVIRONMENT_WIDTH +
           min((int)column, ENVIRONMENT_WIDTH - 1);
}

static bool shows_sun(const Scene* scene, float3 direction)
{
    const float3 offset = direction - UNPACK(scene->surroundings->sun_direction);
    return dot(offset, offset) < square(scene->surroundings->sun_reach);
}

static float3 environment_color(const Scene* scene, float3 direction, uint texel)
{
    const float3 color = UNPACK(scene->environment[texel]);
    const float3 sun =
        shows_sun(scene, direction) ? UNPACK(scene->surroundings->sun_radiance) : (float3)(0);
    return UNPACK(scene->surroundings->color) * (color + sun);
}

static float density_towards(const Scene* scene, float3 direction, uint texel)
{
    const float share = scene->surroundings->sun_share;
    const float sine = sqrt(max(0.0f, 1 - direction.y * direction.y));
    const float density = scene->environment_choice[texel].probability *
                          ((float)ENVIRONMENT_WIDTH * ENVIRONMENT_HEIGHT) /
                          (2 * PI * PI * max(sine, 1e-6f));
    const float disc =
        shows_sun(scene, direction) ? 1 / (PI * square(scene->surroundings->sun_reach)) : 0;
    return density * (1 - share) + disc * share;
}
#endif

static float3 environment_light(
    const Scene* scene, float3 from, float3 direction, float* density
)
{
#ifdef HAS_ENVIRONMENT_IMAGE
    const uint texel = environment_texel(scene, direction);
    *density = light_probability(scene, LIGHT_COUNT - 1, from) *
               density_towards(scene, direction, texel);
    return environment_color(scene, direction, texel);
#else
    *density = 0;
    return UNPACK(scene->surroundings->color);
#endif
}

#if LIGHT_COUNT > 0
static float3 facet_light_point(
    const Scene* scene, const __global Light* light, float2 position, float3* radiance
)
{
    const __global Facet* facet = &scene->facets[FACET_COUNT + light->primitive];
    const __global Attributes* attributes = &scene->attributes[light->primitive];

    if (as_uint(facet->origin.w) == TRIANGLE)
    {
        const float root = sqrt(position.x);
        position = (float2)(1 - root, position.y * root);
    }

    const float3 point =
        facet->origin.xyz + facet->edge1.xyz * position.x + facet->edge2.xyz * position.y;
    const float2 a = (float2)(attributes->uvs[0].x, attributes->uvs[0].y);
    const float2 b = (float2)(attributes->uvs[1].x, attributes->uvs[1].y);
    const float2 c = (float2)(attributes->uvs[2].x, attributes->uvs[2].y);
    const __global Material* material = &scene->materials[attributes->material];

    *radiance =
        texture_color(
            scene, material->texture, a + (b - a) * position.x + (c - a) * position.y, point
        ) *
        material->intensity;
    return point;
}

#ifdef HAS_SHAPES
static float3 sphere_light_color(const Scene* scene, const __global Light* light, float3 point)
{
    const __global Shape* shape = &scene->shapes[light->primitive];
    const __global Material* material = &scene->materials[shape->material];
    const float3 in_object = normalize(transform_point(&shape->to_object, point));
    const float2 uv = (float2)(around_y(in_object), acos(clamp(-in_object.y, -1.0f, 1.0f)) / PI);
    return texture_color(scene, material->texture, uv, point) * material->intensity;
}
#endif

#ifdef HAS_ENVIRONMENT_IMAGE
static float sample_environment(
    const Scene* scene, Sampler* sampler, float3* direction, float3* radiance
)
{
    const __global Surroundings* surroundings = scene->surroundings;

    if (surroundings->sun_share > 0 && next_1d(sampler) < surroundings->sun_share)
    {
        const float2 random = next_2d(sampler);
        const float height = random.x * square(surroundings->sun_reach) / 2;
        const float sine = sqrt(height * (2 - height));
        const float angle = 2 * PI * random.y;
        const Basis basis = basis_around(UNPACK(surroundings->sun_direction));

        *direction =
            to_world(&basis, (float3)(sine * cos(angle), sine * sin(angle), 1 - height));
        const uint texel = environment_texel(scene, *direction);
        *radiance = environment_color(scene, *direction, texel);
        return density_towards(scene, *direction, texel);
    }

    const uint texel = pick(
        scene->environment_choice, ENVIRONMENT_WIDTH * ENVIRONMENT_HEIGHT, next_1d(sampler)
    );
    const float2 random = next_2d(sampler);
    const float column = (texel % ENVIRONMENT_WIDTH + random.x) / ENVIRONMENT_WIDTH;
    const float inclination = (texel / ENVIRONMENT_WIDTH + random.y) / ENVIRONMENT_HEIGHT * PI;
    const float azimuth = (column - 0.5f - surroundings->rotation / 360) * 2 * PI;
    const float sine = sin(inclination);

    *direction = (float3)(sine * cos(azimuth), cos(inclination), -sine * sin(azimuth));
    *radiance = environment_color(scene, *direction, texel);
    return density_towards(scene, *direction, texel);
}
#endif

static bool sample_light(
    const Scene* scene, float3 from, Sampler* sampler, float3* direction, float* distance,
    float3* radiance, float* density
)
{
#ifdef WEIGHS_LIGHTS
    float weights[LIGHT_COUNT];
    const float total = weigh_lights(scene, from, weights);
    float left = next_1d(sampler) * total;
    uint choice = LIGHT_COUNT;

    for (uint index = 0; index < LIGHT_COUNT && left >= 0; ++index)
    {
        if (weights[index] > 0)
        {
            choice = index;
            left -= weights[index];
        }
    }

    if (choice == LIGHT_COUNT)
    {
        return false;
    }

    const float probability = weights[choice] / total;
#elif defined(HAS_LIGHT_TREE)
    float probability;
    const uint choice = choose_in_tree(scene, from, next_1d(sampler), &probability);

    if (choice == LIGHT_COUNT)
    {
        return false;
    }
#else
    const uint choice = 0;
    const float probability = 1;
#endif
    const __global Light* light = &scene->lights[choice];

    if (light->kind == FACET_LIGHT)
    {
        const float3 point = facet_light_point(scene, light, next_2d(sampler), radiance);
        const float3 to_light = point - from;
        const float distance_squared = dot(to_light, to_light);
        *distance = sqrt(distance_squared);
        *direction = to_light / *distance;

        const float cosine = -dot(*direction, UNPACK(light->normal));

        if (!(cosine > 1e-6f))
        {
            return false;
        }

        *density = probability * distance_squared / (cosine * light->area);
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

        *radiance = sphere_light_color(scene, light, from + *direction * reach);
        *density = probability / (2 * PI * cap);
        return true;
    }
#endif

#ifdef HAS_ENVIRONMENT_IMAGE
    *distance = INFINITY;
    *density = probability * sample_environment(scene, sampler, direction, radiance);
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
    const float probability = light_probability(scene, surface->light, from);

    if (light->kind == SPHERE_LIGHT)
    {
        const float3 to_center = UNPACK(light->center) - from;
        const float sine_squared = square(light->radius) / dot(to_center, to_center);
        return sine_squared < 1 ? probability / (2 * PI * cap_height(sine_squared)) : 0;
    }

    const float3 to_light = surface->point - from;
    const float cosine = max(fabs(dot(direction, surface->outward)), 1e-6f);
    return probability * dot(to_light, to_light) / (cosine * light->area);
}
