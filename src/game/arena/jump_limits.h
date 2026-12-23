#ifndef JUMP_LIMITS_H
#define JUMP_LIMITS_H

#include "core/types.h"

typedef struct JumpLimits
{
    i32 rise_tiles;
    i32 gap_tiles;
} JumpLimits;

JumpLimits jump_limits_from_player(void);

#endif
