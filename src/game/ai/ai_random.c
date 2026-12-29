#include "ai_internal.h"

#define SEED_FACTOR 0x6C8E9CF5u
#define RANDOM_INCREMENT 0x9E3779B9u
#define RANDOM_BITS 24

static u32 scramble(u32 value)
{
    value = (value ^ (value >> 16)) * 0x85EBCA6Bu;
    value = (value ^ (value >> 13)) * 0xC2B2AE35u;
    return value ^ (value >> 16);
}

void ai_set_seed(AIController *ai, u32 seed)
{
    if (ai)
        ai->random_state = scramble(seed * SEED_FACTOR + RANDOM_INCREMENT);
}

f32 ai_random_unit(AIController *ai)
{
    ai->random_state += RANDOM_INCREMENT;
    return (f32)(scramble(ai->random_state) >> (32 - RANDOM_BITS)) / (f32)(1u << RANDOM_BITS);
}

f32 ai_random_between(AIController *ai, f32 low, f32 high)
{
    return low + (high - low) * ai_random_unit(ai);
}

bool ai_chance(AIController *ai, f32 probability)
{
    return ai_random_unit(ai) < probability;
}
