#if defined(HAS_TANGLECUBE) || defined(HAS_MOEBIUS)
typedef struct
{
    float powers[5];
} Polynomial;

typedef struct
{
    float3 origin;
    float3 direction;
    float from;
    float to;
    float start;
    float speed;
} Section;

static float polynomial_at(const Polynomial* polynomial, float t)
{
    const float* p = polynomial->powers;
    return (((p[4] * t + p[3]) * t + p[2]) * t + p[1]) * t + p[0];
}

static Polynomial derivative_of(const Polynomial* polynomial)
{
    const float* p = polynomial->powers;
    const Polynomial result = {{p[1], 2 * p[2], 3 * p[3], 4 * p[4], 0}};
    return result;
}

static float root_between(
    const Polynomial* polynomial, const Polynomial* slope, float low, float high
)
{
    const bool is_rising = polynomial_at(polynomial, low) < 0;

    if (is_rising == (polynomial_at(polynomial, high) < 0))
    {
        return INFINITY;
    }

    float root = (low + high) / 2;

    for (int step = 0; step < 32; ++step)
    {
        const float value = polynomial_at(polynomial, root);

        if ((value < 0) == is_rising)
        {
            low = root;
        }
        else
        {
            high = root;
        }

        const float guess = root - value / polynomial_at(slope, root);
        const float next = guess > low && guess < high ? guess : (low + high) / 2;

        if (fabs(next - root) < 1e-7f)
        {
            return next;
        }

        root = next;
    }

    return root;
}

static int turning_points(
    const Polynomial* slope, float from, float to, float* turns
)
{
    const Polynomial bend = derivative_of(slope);
    const float* b = bend.powers;
    float bends[4];
    int bend_count = 0;
    bends[bend_count++] = from;

    const float inside = b[1] * b[1] - 4 * b[2] * b[0];

    if (fabs(b[2]) > 1e-9f && inside > 0)
    {
        const float reach = sqrt(inside) / fabs(2 * b[2]);
        const float middle = -b[1] / (2 * b[2]);

        if (middle - reach > from && middle - reach < to)
        {
            bends[bend_count++] = middle - reach;
        }

        if (middle + reach > from && middle + reach < to)
        {
            bends[bend_count++] = middle + reach;
        }
    }
    else if (-b[0] / b[1] > from && -b[0] / b[1] < to)
    {
        bends[bend_count++] = -b[0] / b[1];
    }

    bends[bend_count++] = to;

    int count = 0;
    turns[count++] = from;

    for (int index = 1; index < bend_count; ++index)
    {
        const float turn = root_between(slope, &bend, bends[index - 1], bends[index]);

        if (turn < INFINITY)
        {
            turns[count++] = turn;
        }
    }

    turns[count++] = to;
    return count;
}

static bool section_of(float3 origin, float3 direction, float3 reach, Section* section)
{
    section->speed = length(direction);
    section->direction = direction / section->speed;
    section->start = -dot(origin, section->direction);
    section->origin = origin + section->direction * section->start;

    const float3 inverse = inverse_direction(section->direction);
    const float3 middle = -section->origin * inverse;
    const float3 half_width = fabs(reach * inverse);
    const float3 near = middle - half_width;
    const float3 far = middle + half_width;
    section->from = max(-section->start, max(max(near.x, near.y), near.z));
    section->to = min(min(far.x, far.y), far.z);
    return section->from < section->to;
}

static void skip_surface(Section* section, float value, float3 gradient)
{
    if (section->from == -section->start && fabs(value) < 4e-5f * length(gradient))
    {
        section->from += 8e-5f;
    }
}
#endif

#ifdef HAS_TANGLECUBE
#define TANGLE_REACH 2.2663f

static float tangle_value(float3 point)
{
    const float3 squared = point * point * (TANGLE_REACH * TANGLE_REACH);
    return dot(squared, squared - 5) + 11.8f;
}

static float3 tangle_gradient(float3 point)
{
    const float3 scaled = point * TANGLE_REACH;
    return scaled * (4 * scaled * scaled - 10) * TANGLE_REACH;
}

static float intersect_tanglecube(float3 origin, float3 direction)
{
    Section section;

    if (!section_of(origin, direction, (float3)(1), &section))
    {
        return INFINITY;
    }

    const float3 a = section.origin * TANGLE_REACH;
    const float3 b = section.direction * TANGLE_REACH;
    const float3 aa = a * a;
    const float3 bb = b * b;
    const Polynomial polynomial = {{
        dot(aa, aa - 5) + 11.8f,
        dot(a * b, 4 * aa - 10),
        dot(bb, 6 * aa - 5),
        4 * dot(a * b, bb),
        dot(bb, bb),
    }};
    const Polynomial slope = derivative_of(&polynomial);

    skip_surface(&section, tangle_value(origin), tangle_gradient(origin));

    float turns[5];
    const int count = turning_points(&slope, section.from, section.to, turns);

    for (int index = 1; index < count; ++index)
    {
        const float root = root_between(&polynomial, &slope, turns[index - 1], turns[index]);

        if (root < INFINITY)
        {
            return (root + section.start) / section.speed;
        }
    }

    return INFINITY;
}
#endif

#ifdef HAS_MOEBIUS
typedef struct
{
    float angle;
    float across;
    float gap;

    // * the same equation also draws the line of the opposite side of the circle.
    float gap_to_opposite;
} RibbonPlace;

static RibbonPlace ribbon_place(float3 point)
{
    const float angle = atan2(-point.z, point.x);
    const float cosine = cos(angle / 2);
    const float sine = sin(angle / 2);
    const float out = length(point.xz) - 1;
    const RibbonPlace result = {
        angle,
        out * cosine + point.y * sine,
        fabs(point.y * cosine - out * sine),
        fabs(point.y * sine - (out + 2) * cosine),
    };
    return result;
}

static float moebius_value(float3 point)
{
    return -point.z * (dot(point, point) - 1) -
           2 * point.y * (point.x + dot(point.xz, point.xz));
}

static float3 moebius_gradient(float3 p)
{
    return (float3)(
        -2 * p.x * p.z - 2 * p.y * (1 + 2 * p.x),
        -2 * p.y * p.z - 2 * (p.x + dot(p.xz, p.xz)),
        1 - dot(p, p) - 2 * p.z * p.z - 4 * p.y * p.z
    );
}

static float intersect_moebius(float3 origin, float3 direction, float half_width)
{
    const float reach = 1 + half_width;
    Section section;

    if (!section_of(origin, direction, (float3)(reach, half_width, reach), &section))
    {
        return INFINITY;
    }

    const float3 o = section.origin;
    const float3 d = section.direction;
    const float3 squared = (float3)(dot(o, o) - 1, 2 * dot(o, d), dot(d, d));
    const float3 ring =
        (float3)(o.x + dot(o.xz, o.xz), d.x + 2 * dot(o.xz, d.xz), dot(d.xz, d.xz));
    const Polynomial polynomial = {{
        -o.z * squared.x - 2 * o.y * ring.x,
        -o.z * squared.y - d.z * squared.x - 2 * (o.y * ring.y + d.y * ring.x),
        -o.z * squared.z - d.z * squared.y - 2 * (o.y * ring.z + d.y * ring.y),
        -d.z * squared.z - 2 * d.y * ring.z,
        0,
    }};
    const Polynomial slope = derivative_of(&polynomial);

    if (ribbon_place(origin).gap < 1e-3f)
    {
        skip_surface(&section, moebius_value(origin), moebius_gradient(origin));
    }

    float turns[5];
    const int count = turning_points(&slope, section.from, section.to, turns);

    for (int index = 1; index < count; ++index)
    {
        const float root = root_between(&polynomial, &slope, turns[index - 1], turns[index]);

        if (root < INFINITY)
        {
            const RibbonPlace place = ribbon_place(o + d * root);

            if (fabs(place.across) <= half_width && place.gap <= place.gap_to_opposite)
            {
                return (root + section.start) / section.speed;
            }
        }
    }

    return INFINITY;
}
#endif
