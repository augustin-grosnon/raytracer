static float3 transform_vector(const __global Transform* transform, float3 value)
{
    return UNPACK(transform->x) * value.x + UNPACK(transform->y) * value.y +
           UNPACK(transform->z) * value.z;
}

static float3 transform_point(const __global Transform* transform, float3 value)
{
    return transform_vector(transform, value) + UNPACK(transform->translation);
}

static float3 transform_transposed(const __global Transform* transform, float3 value)
{
    return (float3)(
        dot(UNPACK(transform->x), value),
        dot(UNPACK(transform->y), value),
        dot(UNPACK(transform->z), value)
    );
}

static float largest(float3 value)
{
    return max(value.x, max(value.y, value.z));
}

static float luminance(float3 color)
{
    return dot(color, (float3)(0.2126f, 0.7152f, 0.0722f));
}

static float square(float value)
{
    return value * value;
}

static Basis basis_around(float3 normal)
{
    const float sign = copysign(1.0f, normal.z);
    const float a = -1 / (sign + normal.z);
    const float b = normal.x * normal.y * a;

    return (Basis){
        (float3)(1 + sign * normal.x * normal.x * a, sign * b, -sign * normal.x),
        (float3)(b, sign + normal.y * normal.y * a, -normal.y),
        normal,
    };
}

static float3 to_world(const Basis* basis, float3 value)
{
    return basis->tangent * value.x + basis->bitangent * value.y + basis->normal * value.z;
}

static float3 to_local(const Basis* basis, float3 value)
{
    return (float3)(
        dot(value, basis->tangent), dot(value, basis->bitangent), dot(value, basis->normal)
    );
}

static float3 inverse_direction(float3 direction)
{
    const float3 tiny = copysign((float3)(1e-18f), direction);
    return 1 / select(direction, tiny, isless(fabs(direction), (float3)(1e-18f)));
}
