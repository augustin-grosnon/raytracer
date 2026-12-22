#ifdef HAS_NOISE
static float noise(const Scene* scene, float3 point)
{
    const float3 cell = floor(point);
    const float3 offset = point - cell;
    const float3 weight = offset * offset * (3 - 2 * offset);
    const int3 base = convert_int3(cell);
    float sum = 0;

    for (int corner = 0; corner < 8; ++corner)
    {
        const int3 step = (int3)(corner & 1, (corner >> 1) & 1, corner >> 2);
        const uint3 index = as_uint3(base + step) & 255;
        const uint hash = scene->noise->permutations[0][index.x] ^
                          scene->noise->permutations[1][index.y] ^
                          scene->noise->permutations[2][index.z];
        const float3 share = select(1 - weight, weight, step == 1);

        sum += share.x * share.y * share.z *
               dot(UNPACK(scene->noise->gradients[hash]), offset - convert_float3(step));
    }

    return sum;
}

static float turbulence(const Scene* scene, float3 point)
{
    float sum = 0;
    float weight = 1;

    for (int octave = 0; octave < 7; ++octave)
    {
        sum += weight * noise(scene, point);
        weight *= 0.5f;
        point *= 2;
    }

    return fabs(sum);
}
#endif

#ifdef HAS_IMAGES
static float3 to_linear(float3 value)
{
    return select(
        pow((value + 0.055f) / 1.055f, (float3)(2.4f)),
        value / 12.92f,
        islessequal(value, (float3)(0.04045f))
    );
}

static int wrap(int value, int size)
{
    const int remainder = value % size;
    return remainder < 0 ? remainder + size : remainder;
}

static float3 texel(const Scene* scene, uint image, int x, int y, bool is_color)
{
    const ImageInfo info = scene->images[image];
    const uchar4 value =
        scene->texels[info.offset + wrap(y, info.height) * info.width + wrap(x, info.width)];
    const float3 color = convert_float3(value.xyz) / 255;
    return is_color ? to_linear(color) : color;
}

static float3 sample_image(const Scene* scene, uint image, float2 uv, bool is_color)
{
    const float x = uv.x * scene->images[image].width - 0.5f;
    const float y = (1 - uv.y) * scene->images[image].height - 0.5f;
    const int left = (int)floor(x);
    const int top = (int)floor(y);
    const float right = x - left;
    const float bottom = y - top;

    return mix(
        mix(texel(scene, image, left, top, is_color),
            texel(scene, image, left + 1, top, is_color),
            right),
        mix(texel(scene, image, left, top + 1, is_color),
            texel(scene, image, left + 1, top + 1, is_color),
            right),
        bottom
    );
}
#endif

static float3 texture_color(const Scene* scene, uint index, float2 uv, float3 point)
{
#ifdef HAS_CHECKER
    while (scene->textures[index].kind == CHECKER)
    {
        const __global Texture* checker = &scene->textures[index];
        const int3 cell = convert_int3(floor(point * checker->frequency));
        index = (cell.x + cell.y + cell.z) & 1 ? checker->odd : checker->even;
    }
#endif

    const __global Texture* texture = &scene->textures[index];
    const float3 color = UNPACK(texture->color);

    switch (texture->kind)
    {
#ifdef HAS_NOISE
    case NOISE:
        return color * (0.5f * (1 + noise(scene, point * texture->frequency)));

    case TURBULENCE:
        return color * turbulence(scene, point * texture->frequency);

    case MARBLE:
        return color *
               (0.5f * (1 + sin(texture->frequency * point.z + 10 * turbulence(scene, point))));
#endif

#ifdef HAS_IMAGES
    case IMAGE:
        return color * sample_image(scene, texture->image, uv, true);
#endif
    }

    return color;
}
