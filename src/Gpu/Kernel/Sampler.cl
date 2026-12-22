static uint mix_bits(uint value)
{
    value ^= value >> 16;
    value *= 0x85ebca6bu;
    value ^= value >> 13;
    value *= 0xc2b2ae35u;
    value ^= value >> 16;
    return value;
}

static uint combine_bits(uint seed, uint value)
{
    return seed ^ (value + 0x9e3779b9u + (seed << 6) + (seed >> 2));
}

static uint reverse_bits(uint value)
{
    value = (value << 16) | (value >> 16);
    value = ((value & 0x00ff00ffu) << 8) | ((value >> 8) & 0x00ff00ffu);
    value = ((value & 0x0f0f0f0fu) << 4) | ((value >> 4) & 0x0f0f0f0fu);
    value = ((value & 0x33333333u) << 2) | ((value >> 2) & 0x33333333u);
    return ((value & 0x55555555u) << 1) | ((value >> 1) & 0x55555555u);
}

static uint reversed_sobol(uint index)
{
    index ^= index >> 16;
    index ^= (index & 0xff00ff00u) >> 8;
    index ^= (index & 0xf0f0f0f0u) >> 4;
    index ^= (index & 0xccccccccu) >> 2;
    index ^= (index & 0xaaaaaaaau) >> 1;
    return index;
}

static uint scramble_reversed(uint value, uint seed)
{
    value ^= value * 0x3d20adeau;
    value += seed;
    value *= (seed >> 16) | 1;
    value ^= value * 0x05526c56u;
    value ^= value * 0x53a22864u;
    return value;
}

static float to_unit(uint value)
{
    return (value >> 8) * 0x1p-24f;
}

static float2 next_2d(Sampler* sampler)
{
    const uint seed = mix_bits(combine_bits(sampler->seed, sampler->dimension++));
    const uint index = reverse_bits(scramble_reversed(sampler->reversed_sample, seed));

    return (float2)(
        to_unit(reverse_bits(scramble_reversed(index, mix_bits(seed + 1)))),
        to_unit(reverse_bits(scramble_reversed(reversed_sobol(index), mix_bits(seed + 2))))
    );
}

static float next_1d(Sampler* sampler)
{
    const uint seed = mix_bits(combine_bits(sampler->seed, sampler->dimension++));
    const uint index = reverse_bits(scramble_reversed(sampler->reversed_sample, seed));

    return to_unit(reverse_bits(scramble_reversed(index, mix_bits(seed + 1))));
}

static float next_independent(Sampler* sampler)
{
    return to_unit(
        mix_bits(combine_bits(sampler->seed, sampler->dimension++) ^ sampler->reversed_sample)
    );
}
