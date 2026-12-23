#ifndef AI_TYPES_H
#define AI_TYPES_H

#include "core/types.h"

typedef enum AIDifficulty
{
    AI_DIFFICULTY_EASY = 0,
    AI_DIFFICULTY_MEDIUM,
    AI_DIFFICULTY_HARD,
    AI_DIFFICULTY_EXPERT
} AIDifficulty;

#define AI_DIFFICULTY_COUNT 4

typedef enum AIPlan
{
    AI_PLAN_HOLD = 0,
    AI_PLAN_ADVANCE,
    AI_PLAN_RETREAT,
    AI_PLAN_STRIKE,
    AI_PLAN_DISARM,
    AI_PLAN_THROW,
    AI_PLAN_DIVE,
    AI_PLAN_SLIDE,
    AI_PLAN_LEAP,
    AI_PLAN_COUNT
} AIPlan;

#endif
