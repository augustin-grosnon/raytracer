static float3 offset_point(float3 point, float3 outward, float3 direction, float reach)
{
    const float distance = max(1e-5f, 1e-5f * reach);
    return point + outward * (dot(direction, outward) < 0 ? -distance : distance);
}

static float largest_magnitude(float3 value)
{
    return largest(fabs(value));
}

static Surface surface_at(const Scene* scene, const Ray* ray, const Hit* hit)
{
    Surface result;
    float3 normal;
    float3 tangent;

#ifdef HAS_SHAPES
    if (hit->is_shape)
    {
        const __global Shape* shape = &scene->shapes[hit->primitive];
        result.point = shape_point(
            shape, ray->origin + ray->direction * hit->distance, &normal, &tangent, &result.uv
        );
        result.outward = normal;
        result.material = shape->material;
        result.medium = shape->medium;
        result.light = shape->light;
        result.reach = max(
            max(largest_magnitude(result.point), largest_magnitude(UNPACK(shape->to_world.x))),
            max(largest_magnitude(UNPACK(shape->to_world.y)),
                largest_magnitude(UNPACK(shape->to_world.z)))
        );
    }
    else
#endif
    {
        const __global Attributes* attributes = &scene->attributes[hit->primitive];
        const __global Facet* facet = &scene->facets[FACET_COUNT + hit->primitive];
        const float3 edge1 = facet->edge1.xyz;
        const float3 edge2 = facet->edge2.xyz;
        const float2 a = (float2)(attributes->uvs[0].x, attributes->uvs[0].y);
        const float2 along1 = (float2)(attributes->uvs[1].x, attributes->uvs[1].y) - a;
        const float2 along2 = (float2)(attributes->uvs[2].x, attributes->uvs[2].y) - a;
        const float determinant = along1.x * along2.y - along2.x * along1.y;
        const float3 normal_a = UNPACK(attributes->normals[0]);
        const float3 smooth = normal_a + (UNPACK(attributes->normals[1]) - normal_a) * hit->u +
                              (UNPACK(attributes->normals[2]) - normal_a) * hit->v;

        result.point = facet->origin.xyz + edge1 * hit->u + edge2 * hit->v;
        result.outward = normalize(cross(edge1, edge2));
        result.uv = a + along1 * hit->u + along2 * hit->v;
        result.material = attributes->material;
        result.medium = attributes->medium;
        result.light = attributes->light;
        result.reach = largest_magnitude(result.point);
        normal = dot(smooth, smooth) > 0 ? normalize(smooth) : result.outward;
        tangent = determinant == 0 ? edge1 : (edge1 * along2.y - edge2 * along1.y) / determinant;
    }

    result.is_front = dot(ray->direction, result.outward) < 0;

    const float3 facing = result.is_front ? normal : -normal;

#ifdef HAS_NORMAL_MAPS
    const int map = scene->materials[result.material].normal_map;

    if (map != NONE)
    {
        const float3 along = tangent - normal * dot(normal, tangent);
        Basis basis = basis_around(facing);

        if (dot(along, along) >= 1e-12f)
        {
            basis.tangent = normalize(along);
            basis.bitangent = cross(normal, basis.tangent);
        }

        const float3 in_object = sample_image(scene, map, result.uv, false) * 2 - 1;
        result.shading = basis_around(normalize(to_world(&basis, in_object)));
    }
    else
#endif
    {
        result.shading = basis_around(facing);
    }

    if (dot(result.shading.normal, ray->direction) >= 0)
    {
        result.shading = basis_around(result.is_front ? result.outward : -result.outward);
    }

#ifdef HAS_BRUSHED
    const __global Material* material = &scene->materials[result.material];

    if (material->brushed > 0)
    {
        const float3 shown = result.shading.normal;
        const float3 strokes = UNPACK(material->strokes);
        const float3 along = strokes - shown * dot(shown, strokes);

        if (dot(along, along) >= 1e-12f)
        {
            result.shading.tangent = normalize(along);
            result.shading.bitangent = cross(shown, result.shading.tangent);
        }
    }
#endif

    return result;
}
