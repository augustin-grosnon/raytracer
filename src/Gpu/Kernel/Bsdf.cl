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

static float masking_lambda(float cosine, float alpha_squared)
{
    const float cosine_squared = cosine * cosine;
    return (sqrt(1 + alpha_squared * (1 - cosine_squared) / cosine_squared) - 1) / 2;
}

typedef struct
{
    uint kind;
    float3 color;
    float alpha;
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

static Bsdf bsdf_at(const Scene* scene, const Surface* surface)
{
    const __global Material* material = &scene->materials[surface->material];

    return (Bsdf){
        material->kind,
        surface_color(scene, surface),
        square(material->roughness),
        surface->is_front || material->kind != GLASS ? 1 / material->refractive_index
                                                     : material->refractive_index,
    };
}

static bool is_exact(const Bsdf* bsdf)
{
    return bsdf->kind == GLASS || (bsdf->kind == METAL && bsdf->alpha < SMOOTHEST_ALPHA);
}

static float coat_share(float coat, float3 color)
{
    return coat / (coat + (1 - coat) * max(luminance(color), 0.05f));
}

static float3 evaluate_bsdf(const Bsdf* bsdf, float3 out, float3 in, float* density)
{
    *density = 0;

    if (is_exact(bsdf) || in.z <= 0 || out.z <= 0)
    {
        return (float3)(0);
    }

    if (bsdf->kind == DIFFUSE)
    {
        *density = in.z / PI;
        return bsdf->color * *density;
    }

#ifdef HAS_GLOSS
    const float alpha_squared = square(max(bsdf->alpha, SMOOTHEST_ALPHA));
    const float3 halfway = normalize(out + in);
    const float base = halfway.z * halfway.z * (alpha_squared - 1) + 1;
    const float distribution = alpha_squared / (PI * base * base) / (4 * out.z);
    const float lambda_out = masking_lambda(out.z, alpha_squared);
    const float specular = distribution / (1 + lambda_out + masking_lambda(in.z, alpha_squared));
    const float specular_density = distribution / (1 + lambda_out);
    const float cosine = dot(out, halfway);

    if (bsdf->kind == METAL)
    {
        const float grazing = fifth_power(clamp(1 - cosine, 0.0f, 1.0f));
        *density = specular_density;
        return (bsdf->color + (1 - bsdf->color) * grazing) * specular;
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

static bool sample_bsdf(
    const Bsdf* bsdf, float3 out, Sampler* sampler, float3* in, float3* weight, float* density
)
{
    *density = 0;

    if (out.z <= 0)
    {
        return false;
    }

    if (bsdf->kind == GLASS)
    {
        const float ratio = bsdf->ratio;

        if (next_1d(sampler) < dielectric_reflectance(out.z, ratio))
        {
            *in = (float3)(-out.x, -out.y, out.z);
            *weight = (float3)(1);
            return true;
        }

        const float sine_squared = ratio * ratio * (1 - out.z * out.z);
        *in = (float3)(-out.x * ratio, -out.y * ratio, -sqrt(max(0.0f, 1 - sine_squared)));
        *weight = bsdf->color;
        return true;
    }

    if (is_exact(bsdf))
    {
        const float grazing = fifth_power(clamp(1 - out.z, 0.0f, 1.0f));
        *in = (float3)(-out.x, -out.y, out.z);
        *weight = bsdf->color + (1 - bsdf->color) * grazing;
        return true;
    }

#ifdef HAS_GLOSS
    const float normal = square((1 - bsdf->ratio) / (1 + bsdf->ratio));
    const bool is_specular =
        bsdf->kind == METAL ||
        (bsdf->kind == PLASTIC &&
         next_1d(sampler) < coat_share(schlick(normal, out.z), bsdf->color));
#else
    const bool is_specular = false;
#endif
    const float2 random = next_2d(sampler);

    if (is_specular)
    {
        const float alpha = max(bsdf->alpha, SMOOTHEST_ALPHA);
        const float3 stretched = normalize((float3)(out.xy * alpha, out.z));
        const float angle = 2 * PI * random.x;
        const float z = (1 - random.y) * (1 + stretched.z) - stretched.z;
        const float sine = sqrt(clamp(1 - z * z, 0.0f, 1.0f));
        const float3 halfway = (float3)(sine * cos(angle), sine * sin(angle), z) + stretched;
        const float3 facet = normalize((float3)(halfway.xy * alpha, max(halfway.z, 1e-6f)));
        *in = facet * (2 * dot(out, facet)) - out;
    }
    else
    {
        const float radius = sqrt(random.x);
        const float angle = 2 * PI * random.y;
        *in = (float3)(radius * cos(angle), radius * sin(angle), sqrt(max(0.0f, 1 - random.x)));
    }

    const float3 reflected = evaluate_bsdf(bsdf, out, *in, density);
    *weight = reflected / *density;
    return *density > 0;
}
