#ifndef ARENA_RANDOM_H
#define ARENA_RANDOM_H

#include "core/types.h"

typedef struct ArenaRandom
{
    u32 state;
} ArenaRandom;

ArenaRandom arena_random_from_parts(const u32 *parts, i32 part_count);
u32 arena_random_next(ArenaRandom *random);
i32 arena_random_range(ArenaRandom *random, i32 minimum, i32 maximum);

#endif
