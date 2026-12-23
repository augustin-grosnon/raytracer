#if defined(HAS_MENGER) || defined(HAS_SIERPINSKI)
#define WALK_STEPS 1024
#define NUDGE 2e-5f

static float without_zero(float value)
{
    return fabs(value) < 1e-12f ? copysign(1e-12f, value) : value;
}
#endif

#ifdef HAS_MENGER
typedef struct
{
    float3 lower;
    float size;
    bool is_solid;
} MengerCell;

static MengerCell menger_cell(float3 place, int levels)
{
    MengerCell cell = {(float3)(0), 1, true};

    for (int level = 0; level < levels && cell.is_solid; ++level)
    {
        cell.size /= 3;
        const float3 digits = clamp(floor((place - cell.lower) / cell.size), 0.0f, 2.0f);
        cell.lower += digits * cell.size;
        cell.is_solid = (digits.x == 1) + (digits.y == 1) + (digits.z == 1) < 2;
    }

    return cell;
}

static bool in_menger(float3 point, int levels)
{
    return max(fabs(point.x), max(fabs(point.y), fabs(point.z))) < 1 &&
           menger_cell((point + 1) / 2, levels).is_solid;
}

static float intersect_menger(float3 origin, float3 direction, int levels)
{
    const float speed = length(direction) / 2;
    direction /= 2 * speed;
    direction = (float3)(
        without_zero(direction.x), without_zero(direction.y), without_zero(direction.z)
    );
    origin = (origin + 1) / 2;

    const float3 first = -origin / direction;
    const float3 second = (1 - origin) / direction;
    const float3 near = min(first, second);
    const float3 far = max(first, second);
    const float entry = max(max(near.x, near.y), near.z);
    const float exit = min(min(far.x, far.y), far.z);
    float distance = max(entry, 0.0f);

    if (!(distance < exit))
    {
        return INFINITY;
    }

    const bool is_solid =
        entry <= 0 && menger_cell(origin + direction * NUDGE, levels).is_solid;

    for (int step = 0; step < WALK_STEPS && distance + NUDGE < exit; ++step)
    {
        const MengerCell cell = menger_cell(origin + direction * (distance + NUDGE), levels);

        if (cell.is_solid != is_solid)
        {
            return distance / speed;
        }

        const float3 side = cell.lower + select((float3)(0), (float3)(cell.size), direction > 0);
        const float3 leave = (side - origin) / direction;
        distance = max(min(min(leave.x, leave.y), leave.z), distance + NUDGE);
    }

    return is_solid ? exit / speed : INFINITY;
}

static float3 menger_point(float3 point, int levels, float3* normal, float3* tangent, float2* uv)
{
    const float3 axes[3] = {(float3)(1, 0, 0), (float3)(0, 1, 0), (float3)(0, 0, 1)};
    const float side = 2 / pown(3.0f, levels);
    const float3 shift = round((point + 1) / side) * side - 1 - point;
    const float shifts[3] = {shift.x, shift.y, shift.z};
    const float places[3] = {point.x, point.y, point.z};
    float smallest = INFINITY;
    float nearest = INFINITY;
    int chosen = 0;
    bool is_upward = false;

    for (int axis = 0; axis < 3; ++axis)
    {
        const float gap = fabs(shifts[axis]);

        if (gap < smallest)
        {
            const bool above = in_menger(point + axes[axis] * (side * 0.1f), levels);
            const bool below = in_menger(point - axes[axis] * (side * 0.1f), levels);

            if (above != below)
            {
                smallest = gap;
                chosen = axis;
                is_upward = !above;
            }
            else if (smallest == INFINITY && gap < nearest)
            {
                nearest = gap;
                chosen = axis;
                is_upward = places[axis] > 0;
            }
        }
    }

    *normal = is_upward ? axes[chosen] : -axes[chosen];
    *tangent = axes[(chosen + 1) % 3];
    *uv = ((float2)(places[(chosen + 1) % 3], places[(chosen + 2) % 3]) + 1) / 2;
    return point + axes[chosen] * shifts[chosen];
}
#endif

#ifdef HAS_SIERPINSKI
typedef struct
{
    float4 lower;
    float size;
    bool is_solid;
} SierpinskiCell;

static float4 sierpinski_shares(float3 value)
{
    return (float4)(
               value.x + value.y + value.z,
               value.x - value.y - value.z,
               value.y - value.x - value.z,
               value.z - value.x - value.y
           ) /
           4;
}

static SierpinskiCell sierpinski_cell(float4 shares, int levels)
{
    SierpinskiCell cell = {(float4)(0), 1, true};

    for (int level = 0; level < levels && cell.is_solid; ++level)
    {
        cell.size /= 2;
        const float4 inside = shares - cell.lower;

        if (inside.x >= cell.size)
        {
            cell.lower.x += cell.size;
        }
        else if (inside.y >= cell.size)
        {
            cell.lower.y += cell.size;
        }
        else if (inside.z >= cell.size)
        {
            cell.lower.z += cell.size;
        }
        else if (inside.w >= cell.size)
        {
            cell.lower.w += cell.size;
        }
        else
        {
            cell.is_solid = false;
        }
    }

    return cell;
}

static bool in_sierpinski(float3 point, int levels)
{
    const float4 shares = sierpinski_shares(point) + 0.25f;
    return all(shares > 0) && sierpinski_cell(shares, levels).is_solid;
}

static float intersect_sierpinski(float3 ray_origin, float3 ray_direction, int levels)
{
    const float speed = length(ray_direction);
    const float4 origin = sierpinski_shares(ray_origin) + 0.25f;
    const float4 slope = sierpinski_shares(ray_direction / speed);
    const float4 direction = (float4)(
        without_zero(slope.x), without_zero(slope.y), without_zero(slope.z), without_zero(slope.w)
    );
    const int4 is_rising = direction > 0;
    const float4 crossing = -origin / direction;
    const float4 enter = select((float4)(-INFINITY), crossing, is_rising);
    const float4 leave = select(crossing, (float4)(INFINITY), is_rising);
    const float entry = max(max(enter.x, enter.y), max(enter.z, enter.w));
    const float exit = min(min(leave.x, leave.y), min(leave.z, leave.w));
    float distance = max(entry, 0.0f);

    if (!(distance < exit))
    {
        return INFINITY;
    }

    const bool is_solid =
        entry <= 0 && sierpinski_cell(origin + direction * NUDGE, levels).is_solid;

    for (int step = 0; step < WALK_STEPS && distance + NUDGE < exit; ++step)
    {
        const SierpinskiCell cell =
            sierpinski_cell(origin + direction * (distance + NUDGE), levels);

        if (cell.is_solid != is_solid)
        {
            return distance / speed;
        }

        const float4 upper =
            cell.is_solid ? (float4)(INFINITY) : (cell.lower + cell.size - origin) / direction;
        const float4 sides = select((cell.lower - origin) / direction, upper, is_rising);
        distance =
            max(min(min(sides.x, sides.y), min(sides.z, sides.w)), distance + NUDGE);
    }

    return is_solid ? exit / speed : INFINITY;
}

static float3 sierpinski_point(
    float3 point, int levels, float3* normal, float3* tangent, float2* uv
)
{
    const float3 corners[4] = {
        (float3)(1, 1, 1), (float3)(1, -1, -1), (float3)(-1, 1, -1), (float3)(-1, -1, 1)
    };
    const float side = 1 / pown(2.0f, levels);
    const float4 place = sierpinski_shares(point) + 0.25f;
    const float4 shift = round(place / side) * side - place;
    const float shares[4] = {place.x, place.y, place.z, place.w};
    const float shifts[4] = {shift.x, shift.y, shift.z, shift.w};
    float smallest = INFINITY;
    float nearest = INFINITY;
    int chosen = 0;

    for (int index = 0; index < 4; ++index)
    {
        const float gap = fabs(shifts[index]);

        if (gap < smallest)
        {
            const float3 probe = corners[index] * (side * 0.1f);

            if (in_sierpinski(point + probe, levels) && !in_sierpinski(point - probe, levels))
            {
                smallest = gap;
                chosen = index;
            }
            else if (smallest == INFINITY && gap < nearest)
            {
                nearest = gap;
                chosen = index;
            }
        }
    }

    const int along = (chosen + 1) % 4;
    const int across = (chosen + 2) % 4;
    *normal = -corners[chosen];
    *tangent = corners[along] - corners[across];
    *uv = (float2)(shares[along], shares[across]);
    return point + corners[chosen] * (shifts[chosen] * 4 / 3);
}
#endif
