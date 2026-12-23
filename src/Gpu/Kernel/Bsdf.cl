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

static float average(float3 value)
{
    return (value.x + value.y + value.z) / 3;
}

typedef struct
{
    const __global Material* material;
    uint kind;
    float3 color;
    bool is_inside;
    float2 alpha;
    float viewer_index;
    float ratio;
} Bsdf;

static float3 surface_color(const Scene* scene, const Surface* surface)
{
    return texture_color(
        scene,
        scene->materials[surface->material].texture,
        surface->uv,
        offset_point(surface->point, surface->outward, -surface->outward, surface->reach * 10)
    );
}

static bool is_smooth(const __global Material* material)
{
    const bool is_polished = square(material->roughness) < SMOOTHEST_ALPHA;
    const bool bends_light =
        material->refractive_index < 0.999f || material->refractive_index > 1.001f;

    return (material->kind == METAL && is_polished) ||
           (material->kind == GLASS && (is_polished || material->is_thin || !bends_light));
}

#ifdef HAS_DISPERSION
static float color_bump(float wavelength, float center, float width)
{
    const float distance = fabs(wavelength - center) / width;
    return distance >= 1 ? 0 : square(cos(distance * PI / 2)) / width;
}

static float split_colors(
    const __global Material* material, float3* color, float wavelength, Sampler* sampler
)
{
    if (material->dispersion <= 0 || wavelength >= 0)
    {
        return wavelength;
    }

    const float result = next_1d(sampler);
    *color *= (float3)(
        color_bump(result, 0.75f, 0.25f),
        color_bump(result, 0.47f, 0.23f),
        color_bump(result, 0.2f, 0.2f)
    );
    return result;
}

static float index_at(const __global Material* material, float wavelength)
{
    const float micrometers = 0.4f + 0.3f * wavelength;
    return wavelength < 0 ? material->refractive_index
                          : material->refractive_index +
                                material->dispersion *
                                    (1 / square(micrometers) - 2.896f) / 3.268f;
}
#else
#define split_colors(material, color, wavelength, sampler) (-1.0f)
#define index_at(material, wavelength) ((material)->refractive_index)
#endif

static float2 alpha_of(const __global Material* material)
{
    if (is_smooth(material))
    {
        return (float2)(0);
    }

    const float alpha = square(material->roughness);
#ifdef HAS_BRUSHED
    const float stretch =
        material->kind == METAL ? sqrt(1 - 0.95f * clamp(material->brushed, 0.0f, 1.0f)) : 1;
    return clamp((float2)(alpha * stretch, alpha / stretch), SMOOTHEST_ALPHA, 1.0f);
#else
    return (float2)(max(alpha, SMOOTHEST_ALPHA));
#endif
}

static Bsdf bsdf_at(
    const Scene* scene, const Surface* surface, float* wavelength, Sampler* sampler
)
{
    const __global Material* material = &scene->materials[surface->material];
    float3 color = surface_color(scene, surface);
    *wavelength = split_colors(material, &color, *wavelength, sampler);

    const float index = index_at(material, *wavelength);
    const bool is_inside =
        !surface->is_front && material->kind == GLASS && !material->is_thin;

    return (Bsdf){
        material,
        material->kind,
        color,
        is_inside,
        alpha_of(material),
        is_inside ? index : 1,
        is_inside ? index : 1 / index,
    };
}

static bool is_exact(const Bsdf* bsdf)
{
    return (bsdf->kind == GLASS || bsdf->kind == METAL) && bsdf->alpha.x == 0;
}

static bool is_focusing(const Bsdf* bsdf)
{
    return (bsdf->kind == GLASS || bsdf->kind == METAL) &&
           (bsdf->alpha.x == 0 || bsdf->material->roughness <= ROUGHEST_FOCUS);
}

static float share_at(const __global float* shares, float cosine)
{
    const float position = clamp(cosine, 0.0f, 1.0f) * 7;
    const uint index = min((uint)position, 6u);
    return mix(shares[index], shares[index + 1], position - index);
}

static float kept_share(const Bsdf* bsdf, float cosine)
{
    return share_at(
        bsdf->is_inside ? bsdf->material->kept_inside : bsdf->material->kept_outside, cosine
    );
}

static float crossing_gain(const Bsdf* bsdf)
{
    return bsdf->material->is_thin || bsdf->kind == PAPER ? 1 : square(bsdf->ratio);
}

static float3 metal_reflectance(float3 color, float cosine)
{
    return color + (1 - color) * fifth_power(clamp(1 - cosine, 0.0f, 1.0f));
}

#ifdef HAS_FILM
static float film_channel(
    float top, float bottom, float path, float shift, float wavelength, float width
)
{
    const float both = top * bottom;
    const float mean = square(1 - top) * bottom / (1 - min(both, 0.9999f));
    const float phase = 2 * PI * path / wavelength;
    const float blur = phase * width / wavelength;
    const float once = (mean - (1 - top)) * sqrt(both);

    return clamp(
        top + mean + 2 * once * exp(-square(blur) / 2) * cos(phase + shift) +
            2 * once * sqrt(both) * exp(-2 * square(blur)) * cos(2 * (phase + shift)),
        0.0f,
        1.0f
    );
}

static float3 film_reflectance(const Bsdf* bsdf, float cosine)
{
    const bool is_metal = bsdf->kind == METAL;
    const float index = bsdf->material->film_index;
    const float to_film = bsdf->viewer_index / index;
    const float top = dielectric_reflectance(cosine, to_film);

    if (top >= 1)
    {
        return (float3)(1);
    }

    const float inside = sqrt(1 - square(to_film) * (1 - square(cosine)));
    const float base_index = bsdf->viewer_index / bsdf->ratio;
    const float3 base = is_metal
                            ? metal_reflectance(bsdf->color, inside)
                            : (float3)(dielectric_reflectance(inside, index / base_index));
    const bool is_flipped_on_top = bsdf->viewer_index < index;
    const bool is_flipped_below = !is_metal && base_index < index;
    const float shift = is_flipped_on_top == is_flipped_below ? 0 : PI;
    const float path = 2 * index * bsdf->material->film_thickness * inside;

    return (float3)(
        film_channel(top, base.x, path, shift, 610, 30),
        film_channel(top, base.y, path, shift, 545, 30),
        film_channel(top, base.z, path, shift, 455, 22)
    );
}
#endif

static float3 reflectance(const Bsdf* bsdf, float cosine)
{
#ifdef HAS_FILM
    if (bsdf->material->film_thickness > 0)
    {
        return film_reflectance(bsdf, cosine);
    }
#endif

    if (bsdf->kind == METAL)
    {
        return metal_reflectance(bsdf->color, cosine);
    }

    const float once = dielectric_reflectance(cosine, bsdf->ratio);
    return (float3)(bsdf->material->is_thin ? 2 * once / (1 + once) : once);
}

#if defined(HAS_GLOSS) || defined(HAS_ROUGH_GLASS)
static float masking_lambda(float3 direction, float2 alpha)
{
    const float2 stretched = direction.xy * alpha;
    return (sqrt(1 + dot(stretched, stretched) / square(direction.z)) - 1) / 2;
}

static float facet_distribution(float3 facet, float2 alpha)
{
    const float2 squeezed = facet.xy / alpha;
    return 1 / (PI * alpha.x * alpha.y *
                square(dot(squeezed, squeezed) + square(facet.z)));
}

static float3 sample_facet(float3 out, float2 alpha, float2 random)
{
    const float3 stretched = normalize((float3)(out.xy * alpha, out.z));
    const float angle = 2 * PI * random.x;
    const float z = (1 - random.y) * (1 + stretched.z) - stretched.z;
    const float sine = sqrt(clamp(1 - z * z, 0.0f, 1.0f));
    const float3 halfway = (float3)(sine * cos(angle), sine * sin(angle), z) + stretched;
    return normalize((float3)(halfway.xy * alpha, max(halfway.z, 1e-6f)));
}
#endif

#ifdef HAS_ROUGH_GLASS
static float3 evaluate_refraction(const Bsdf* bsdf, float3 out, float3 in, float* density)
{
    const float3 sum = out * bsdf->ratio + in;
    const float3 halfway = normalize(sum.z < 0 ? -sum : sum);
    const float cosine_out = dot(out, halfway);
    const float cosine_in = dot(in, halfway);

    if (cosine_out <= 0 || cosine_in >= 0)
    {
        return (float3)(0);
    }

    const float2 alpha = bsdf->alpha;
    const float facing = facet_distribution(halfway, alpha) * cosine_out * -cosine_in /
                         (out.z * square(bsdf->ratio * cosine_out + cosine_in));
    const float lambda_out = masking_lambda(out, alpha);
    const float3 reflected = reflectance(bsdf, cosine_out);

    *density = (1 - average(reflected)) * facing / (1 + lambda_out);
    return bsdf->color * (1 - reflected) *
           (facing / (1 + lambda_out + masking_lambda(in, alpha)) /
            kept_share(bsdf, out.z));
}

static float3 sample_rough_glass(const Bsdf* bsdf, float3 out, Sampler* sampler)
{
    const float3 facet = sample_facet(out, bsdf->alpha, next_2d(sampler));
    const float cosine = dot(out, facet);

    if (next_1d(sampler) < average(reflectance(bsdf, cosine)))
    {
        const float3 direction = facet * (2 * cosine) - out;
        return direction.z > 0 ? direction : (float3)(0);
    }

    const float sine_squared = square(bsdf->ratio) * (1 - cosine * cosine);
    const float3 direction =
        facet * (bsdf->ratio * cosine - sqrt(max(0.0f, 1 - sine_squared))) - out * bsdf->ratio;
    return direction.z < 0 ? direction : (float3)(0);
}
#endif

#ifdef HAS_ROUGH_DIFFUSE
#define ROUGH_DIFFUSE_LOSS (0.5f - 2 / (3 * PI))

static float rough_diffuse_share(float cosine, float roughness)
{
    const float rest = 1 - cosine;
    const float shape =
        rest * (0.0571085289f +
                rest * (0.491881867f + rest * (-0.332181442f + rest * 0.0714429953f)));
    return (1 + roughness * shape) / (1 + ROUGH_DIFFUSE_LOSS * roughness);
}

static float3 rough_diffuse(float3 color, float roughness, float3 out, float3 in)
{
    const float along = in.x * out.x + in.y * out.y;
    const float ridge = along > 0 ? along / max(in.z, out.z) : along;
    const float once = (1 + roughness * ridge) / (1 + ROUGH_DIFFUSE_LOSS * roughness);
    const float mean = (1 + (2.0f / 3 - 28 / (15 * PI)) * roughness) /
                       (1 + ROUGH_DIFFUSE_LOSS * roughness);
    const float again = max(1 - rough_diffuse_share(out.z, roughness), 1e-7f) *
                        max(1 - rough_diffuse_share(in.z, roughness), 1e-7f) /
                        max(1 - mean, 1e-7f);
    return color * once + color * color * mean / (1 - color * (1 - mean)) * again;
}
#endif

#ifdef HAS_VELVET
static float3 evaluate_velvet(const Bsdf* bsdf, float3 out, float3 in)
{
    const __global Material* material = bsdf->material;
    const float3 halfway = normalize(out + in);
    const float power = 1 / clamp(material->roughness, 0.1f, 1.0f);
    const float sine = sqrt(max(0.0f, 1 - square(halfway.z)));
    const float fuzz = (2 + power) * pow(sine, power) / (2 * PI) * in.z /
                       (4 * (out.z + in.z - out.z * in.z)) * material->kept_inside[1];
    const float base = (1 - share_at(material->kept_outside, out.z)) *
                       (1 - share_at(material->kept_outside, in.z)) /
                       (1 - material->kept_inside[0]) * in.z / PI;
    return sqrt(bsdf->color) * fuzz + bsdf->color * base;
}
#endif

static float coat_share(float coat, float3 color)
{
    return coat / (coat + (1 - coat) * max(luminance(color), 0.05f));
}

static float3 evaluate_bsdf(const Bsdf* bsdf, float3 out, float3 in, float* density)
{
    *density = 0;

    if (is_exact(bsdf) || out.z <= 0)
    {
        return (float3)(0);
    }

#ifdef HAS_ROUGH_GLASS
    if (bsdf->kind == GLASS && in.z < 0)
    {
        return evaluate_refraction(bsdf, out, in, density);
    }
#endif

#ifdef HAS_PAPER
    if (bsdf->kind == PAPER)
    {
        const float through = bsdf->material->through;
        *density = (in.z > 0 ? 1 - through : through) * fabs(in.z) / PI;
        return bsdf->color * *density;
    }
#endif

    if (in.z <= 0)
    {
        return (float3)(0);
    }

#ifdef HAS_VELVET
    if (bsdf->kind == VELVET)
    {
        *density = in.z / PI;
        return evaluate_velvet(bsdf, out, in);
    }
#endif

    if (bsdf->kind == DIFFUSE)
    {
        *density = in.z / PI;
#ifdef HAS_ROUGH_DIFFUSE
        if (bsdf->material->roughness > 0)
        {
            return rough_diffuse(bsdf->color, bsdf->material->roughness, out, in) * *density;
        }
#endif
        return bsdf->color * *density;
    }

#if defined(HAS_GLOSS) || defined(HAS_ROUGH_GLASS)
    const float2 alpha = bsdf->alpha;
    const float3 halfway = normalize(out + in);
    const float distribution = facet_distribution(halfway, alpha) / (4 * out.z);
    const float lambda_out = masking_lambda(out, alpha);
    const float specular = distribution / (1 + lambda_out + masking_lambda(in, alpha));
    const float specular_density = distribution / (1 + lambda_out);
    const float cosine = dot(out, halfway);

    if (bsdf->kind == GLASS)
    {
        const float3 reflected = reflectance(bsdf, cosine);
        *density = average(reflected) * specular_density;
        return reflected * (specular / kept_share(bsdf, out.z));
    }

    if (bsdf->kind == METAL)
    {
        const float share = kept_share(bsdf, out.z);
        *density = specular_density;
        return reflectance(bsdf, cosine) * (1 + bsdf->color * ((1 - share) / share)) * specular;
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

// * the share of each color that a glossy coat reflects over a base of this color.
static float3 coat_share_of(const Bsdf* bsdf, float3 color, float3 out, float3 in)
{
#ifdef HAS_GLOSS
    if (bsdf->kind == PLASTIC && out.z > 0 && in.z > 0)
    {
        const float2 alpha = bsdf->alpha;
        const float3 halfway = normalize(out + in);
        const float masking = 1 + masking_lambda(out, alpha) + masking_lambda(in, alpha);
        const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
        const float coat = schlick(normal, dot(out, halfway)) *
                           facet_distribution(halfway, alpha) / (4 * out.z * masking);
        const float base = (1 - schlick(normal, out.z)) * (1 - schlick(normal, in.z)) /
                           (1 - (normal + (1 - normal) / 21)) * in.z / PI;
        return max(coat, 1e-20f) / (max(coat, 1e-20f) + color * base);
    }
#endif
    return (float3)(0);
}

// * the share of the light when the coat is too sharp for lamp paths to find.
static float sharp_coat_share_of(const Bsdf* bsdf, float3 out, float3 in)
{
    return bsdf->material->roughness > ROUGHEST_FOCUS ? 0 : coat_share_of(bsdf, (float3)(luminance(bsdf->color)), out, in).x;
}

#ifdef TARGET_COUNT
static bool has_base(const Bsdf* bsdf)
{
    return bsdf->kind == DIFFUSE || bsdf->kind == PLASTIC;
}

static float entering_base(const Bsdf* bsdf, float3 in)
{
    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    return bsdf->kind == PLASTIC ? 1 - schlick(normal, in.z) : 1;
}

static float3 leaving_base(const Bsdf* bsdf, float3 out)
{
    if (bsdf->kind != PLASTIC)
    {
        return bsdf->color / PI;
    }

    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    return bsdf->color *
           ((1 - schlick(normal, out.z)) / (PI * (1 - (normal + (1 - normal) / 21))));
}
#endif

static bool sample_bsdf(
    const Bsdf* bsdf, float3 out, Sampler* sampler, float3* in, float3* weight, float* density
)
{
    *density = 0;

    if (out.z <= 0)
    {
        return false;
    }

    if (is_exact(bsdf))
    {
        const float3 reflected = reflectance(bsdf, out.z);
        *in = (float3)(-out.x, -out.y, out.z);

        if (bsdf->kind == METAL)
        {
            *weight = reflected;
            return true;
        }

        const float chance = average(reflected);

        if (next_1d(sampler) < chance)
        {
            *weight = reflected / chance;
            return true;
        }

        const float ratio = bsdf->ratio;
        const float sine_squared = ratio * ratio * (1 - out.z * out.z);
        *in = bsdf->material->is_thin
                  ? -out
                  : (float3)(-out.xy * ratio, -sqrt(max(0.0f, 1 - sine_squared)));
        *weight = bsdf->color * (1 - reflected) / (1 - chance);
        return true;
    }

#ifdef HAS_ROUGH_GLASS
    if (bsdf->kind == GLASS)
    {
        *in = sample_rough_glass(bsdf, out, sampler);
        const float3 passed = evaluate_bsdf(bsdf, out, *in, density);
        *weight = passed / *density;
        return *density > 0;
    }
#endif

#ifdef HAS_GLOSS
    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    const bool is_specular =
        bsdf->kind == METAL ||
        (bsdf->kind == PLASTIC &&
         next_1d(sampler) < coat_share(schlick(normal, out.z), bsdf->color));
    const float2 random = next_2d(sampler);

    if (is_specular)
    {
        const float3 facet = sample_facet(out, bsdf->alpha, random);
        *in = facet * (2 * dot(out, facet)) - out;
    }
    else
#else
    const float2 random = next_2d(sampler);
#endif
    {
        const float radius = sqrt(random.x);
        const float angle = 2 * PI * random.y;
        *in = (float3)(radius * cos(angle), radius * sin(angle), sqrt(max(0.0f, 1 - random.x)));
    }

#ifdef HAS_PAPER
    if (bsdf->kind == PAPER && next_1d(sampler) < bsdf->material->through)
    {
        in->z = -in->z;
    }
#endif

    const float3 reflected = evaluate_bsdf(bsdf, out, *in, density);
    *weight = reflected / *density;
    return *density > 0;
}
