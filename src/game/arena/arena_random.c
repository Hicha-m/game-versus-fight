#include "arena_random.h"

#define RANDOM_INCREMENT 0x9E3779B9u

static u32 scramble(u32 value)
{
    value = (value ^ (value >> 16)) * 0x85EBCA6Bu;
    value = (value ^ (value >> 13)) * 0xC2B2AE35u;
    return value ^ (value >> 16);
}

ArenaRandom arena_random_from_parts(const u32 *parts, i32 part_count)
{
    ArenaRandom random = {RANDOM_INCREMENT};
    for (i32 i = 0; i < part_count; i++)
        random.state = scramble(random.state + RANDOM_INCREMENT + parts[i]);
    return random;
}

u32 arena_random_next(ArenaRandom *random)
{
    random->state += RANDOM_INCREMENT;
    return scramble(random->state);
}

i32 arena_random_range(ArenaRandom *random, i32 minimum, i32 maximum)
{
    if (minimum >= maximum)
        return minimum;
    return minimum + (i32)(arena_random_next(random) % (u32)(maximum - minimum + 1));
}
