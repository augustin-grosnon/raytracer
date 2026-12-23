#ifdef HAS_SHAPES
static float2 solve_quadratic(float a, float half_b, float c)
{
    if (fabs(a) < 1e-12f)
    {
        return (float2)(half_b == 0 ? INFINITY : -c / (2 * half_b), INFINITY);
    }

    const float discriminant = half_b * half_b - a * c;

    if (discriminant < 0)
    {
        return (float2)(INFINITY);
    }

    const float q = -(half_b + copysign(sqrt(discriminant), half_b));
    const float first = q / a;
    const float second = q == 0 ? first : c / q;

    return (float2)(min(first, second), max(first, second));
}

static float intersect_sphere(float3 origin, float3 direction)
{
    const float a = dot(direction, direction);
    const float b = dot(origin, direction);
    const float3 closest = origin - direction * (b / a);
    const float discriminant = 1 - dot(closest, closest);

    if (discriminant < 0)
    {
        return INFINITY;
    }

    const float q = -(b + copysign(sqrt(a * discriminant), b));
    const float first = q / a;
    const float second = (dot(origin, origin) - 1) / q;
    const float nearest = min(first, second);
    const float farthest = max(first, second);

    return nearest > 0 ? nearest : (farthest > 0 ? farthest : INFINITY);
}

static float consider_side(float nearest, float distance, float3 origin, float3 direction)
{
    const float y = origin.y + direction.y * distance;
    return distance > 0 && distance < nearest && y >= 0 && y <= 1 ? distance : nearest;
}

static float consider_cap(float nearest, float height, float3 origin, float3 direction)
{
    const float distance = (height - origin.y) / direction.y;
    const float2 point = origin.xz + direction.xz * distance;
    return distance > 0 && distance < nearest && dot(point, point) <= 1 ? distance : nearest;
}

static float2 cylinder_roots(float3 o, float3 d)
{
    return solve_quadratic(dot(d.xz, d.xz), dot(o.xz, d.xz), dot(o.xz, o.xz) - 1);
}

static float2 cone_roots(float3 o, float3 d)
{
    return solve_quadratic(
        dot(d.xz, d.xz) - d.y * d.y, dot(o.xz, d.xz) - o.y * d.y, dot(o.xz, o.xz) - o.y * o.y
    );
}

static float nearest_root(float2 roots)
{
    return roots.x > 0 ? roots.x : (roots.y > 0 ? roots.y : INFINITY);
}

static float torus_distance(float3 point, float tube_radius)
{
    const float ring = sqrt(dot(point.xy, point.xy)) - 1;
    return sqrt(ring * ring + point.z * point.z) - tube_radius;
}

static float intersect_torus(float3 origin, float3 direction, float tube_radius)
{
    const float precision = 2e-5f;
    const float speed = length(direction);
    direction /= speed;

    const float reach = 1 + tube_radius + 1e-3f;
    const float b = dot(origin, direction);
    const float discriminant = b * b - dot(origin, origin) + reach * reach;

    if (discriminant < 0)
    {
        return INFINITY;
    }

    const float exit = sqrt(discriminant) - b;
    float distance = max(0.0f, -b - sqrt(discriminant));

    if (distance == 0 && fabs(torus_distance(origin, tube_radius)) < 4 * precision)
    {
        distance = 8 * precision;
    }

    for (int step = 0; step < 192 && distance < exit; ++step)
    {
        const float gap = fabs(torus_distance(origin + direction * distance, tube_radius));

        if (gap < precision)
        {
            return distance / speed;
        }

        distance += gap;
    }

    return INFINITY;
}

static float intersect_shape(const __global Shape* shape, const Ray* ray, float farthest)
{
    if (shape->round_radius > 0)
    {
        const float scale = 1 / shape->round_radius;
        const float distance =
            intersect_sphere((ray->origin - UNPACK(shape->round_center)) * scale, ray->direction * scale);
        return distance < farthest ? distance : INFINITY;
    }

    const float3 o = transform_point(&shape->to_object, ray->origin);
    const float3 d = transform_vector(&shape->to_object, ray->direction);
    float distance = INFINITY;

    switch (shape->kind)
    {
    case SPHERE:
        distance = intersect_sphere(o, d);
        break;

    case CYLINDER:
    {
        const float2 roots = cylinder_roots(o, d);
        distance = consider_side(distance, roots.x, o, d);
        distance = consider_side(distance, roots.y, o, d);
        distance = consider_cap(distance, 0, o, d);
        distance = consider_cap(distance, 1, o, d);
        break;
    }

    case CONE:
    {
        const float2 roots = cone_roots(o - (float3)(0, 1, 0), d);
        distance = consider_side(distance, roots.x, o, d);
        distance = consider_side(distance, roots.y, o, d);
        distance = consider_cap(distance, 0, o, d);
        break;
    }

    case TORUS:
        distance = intersect_torus(o, d, shape->parameter);
        break;

    case INFINITE_CYLINDER:
        distance = nearest_root(cylinder_roots(o, d));
        break;

    case INFINITE_CONE:
        distance = nearest_root(cone_roots(o, d));
        break;

#ifdef HAS_MENGER
    case MENGER:
        distance = intersect_menger(o, d, (int)shape->parameter);
        break;
#endif

#ifdef HAS_SIERPINSKI
    case SIERPINSKI:
        distance = intersect_sierpinski(o, d, (int)shape->parameter);
        break;
#endif

#ifdef HAS_TANGLECUBE
    case TANGLECUBE:
        distance = intersect_tanglecube(o, d);
        break;
#endif

#ifdef HAS_MOEBIUS
    case MOEBIUS:
        distance = intersect_moebius(o, d, shape->parameter);
        break;
#endif
    }

    return distance < farthest ? distance : INFINITY;
}

static float around_y(float3 point)
{
    return (atan2(-point.z, point.x) + PI) / (2 * PI);
}

static float3 shape_point(
    const __global Shape* shape, float3 position, float3* outward, float3* along, float2* uv
)
{
#ifndef HAS_IMAGES
    if (shape->round_radius > 0)
    {
        const float3 center = UNPACK(shape->round_center);
        *outward = normalize(position - center);
        *along = (float3)(0);
        *uv = (float2)(0);
        return center + *outward * shape->round_radius;
    }
#endif

    float3 in_object = transform_point(&shape->to_object, position);
    const float radius = length(in_object.xz);
    float3 normal = (float3)(0, 1, 0);
    float3 tangent = (float3)(in_object.z, 0, -in_object.x);
    float cap = 0;
    *uv = (float2)(around_y(in_object), 0);

    switch (shape->kind)
    {
    case SPHERE:
        in_object = normalize(in_object);
        normal = in_object;
        uv->y = acos(clamp(-in_object.y, -1.0f, 1.0f)) / PI;
        break;

    case CYLINDER:
        if (min(fabs(in_object.y), fabs(in_object.y - 1)) < fabs(radius - 1))
        {
            cap = in_object.y < 0.5f ? -1 : 1;
            break;
        }

        normal = (float3)(in_object.x, 0, in_object.z);
        uv->y = in_object.y;
        break;

    case CONE:
        if (fabs(in_object.y) < fabs(radius - (1 - in_object.y)))
        {
            cap = -1;
            break;
        }

        normal = (float3)(in_object.x, radius, in_object.z);
        uv->y = in_object.y;
        break;

    case TORUS:
    {
        const float to_axis = length(in_object.xy);
        normal = in_object - (float3)(in_object.xy / to_axis, 0);
        tangent = (float3)(-in_object.y, in_object.x, 0);
        *uv = ((float2)(atan2(in_object.y, in_object.x), atan2(in_object.z, to_axis - 1)) + PI) / (2 * PI);
        break;
    }

    case INFINITE_CYLINDER:
        normal = (float3)(in_object.x, 0, in_object.z);
        uv->y = in_object.y - floor(in_object.y);
        break;

    case INFINITE_CONE:
        normal = (float3)(in_object.x, -in_object.y, in_object.z);
        uv->y = in_object.y - floor(in_object.y);
        break;

#ifdef HAS_MENGER
    case MENGER:
        in_object = menger_point(in_object, (int)shape->parameter, &normal, &tangent, uv);
        break;
#endif

#ifdef HAS_SIERPINSKI
    case SIERPINSKI:
        in_object = sierpinski_point(in_object, (int)shape->parameter, &normal, &tangent, uv);
        break;
#endif

#ifdef HAS_TANGLECUBE
    case TANGLECUBE:
        uv->y = (in_object.y + 1) / 2;
        normal = tangle_gradient(in_object);
        in_object -= normal * (tangle_value(in_object) / dot(normal, normal));
        break;
#endif

#ifdef HAS_MOEBIUS
    case MOEBIUS:
    {
        const RibbonPlace place = ribbon_place(in_object);
        *uv = (float2)(
            (place.angle + PI) / (2 * PI), clamp((place.across / shape->parameter + 1) / 2, 0.0f, 1.0f)
        );
        normal = moebius_gradient(in_object);
        in_object -= normal * (moebius_value(in_object) / dot(normal, normal));
        break;
    }
#endif
    }

    if (cap != 0)
    {
        normal = (float3)(0, cap, 0);
        tangent = (float3)(1, 0, 0);
        *uv = (float2)(in_object.x + 1, 1 - cap * in_object.z) / 2;
    }

    if (dot(tangent, tangent) == 0)
    {
        tangent = (float3)(1, 0, 0);
    }

    if (dot(normal, normal) == 0)
    {
        normal = (float3)(0, 1, 0);
    }

    *outward = normalize(transform_transposed(&shape->to_object, normal));
    *along = normalize(transform_vector(&shape->to_world, tangent));
    return transform_point(&shape->to_world, in_object);
}
#endif
