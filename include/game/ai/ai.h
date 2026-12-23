#ifndef AI_H
#define AI_H

#include "ai_types.h"
#include "game/arena/arena.h"
#include "game/combat/combat.h"

#define AI_HISTORY_SIZE 32

typedef struct AIWaypoint
{
    bool valid;
    bool is_goal;
    f32 x;
    i32 row;
    i32 first_column;
    i32 last_column;
} AIWaypoint;

typedef struct AIPerceptionMemory
{
    FighterState enemy_history[AI_HISTORY_SIZE];
    i32 newest;
    i32 count;
    i32 room_index;
    Vec2 last_position;
} AIPerceptionMemory;

typedef struct AITravelMemory
{
    AIWaypoint waypoint;
    Vec2 goal;
    f32 route_timer;
    PlayerCommand steering;
    f32 steering_timer;
    f32 progress_x;
    f32 stuck_time;
    f32 detour_timer;
    i32 detour_direction;
} AITravelMemory;

typedef struct AIDuelMemory
{
    AIPlan plan;
    f32 plan_timer;
    f32 guard_timer;
    f32 windup_timer;
    f32 reflex_timer;
    f32 strike_gap;
    bool shadows_guard;
    bool strike_announced;
    bool dodges_throw;
    bool throw_seen;
    bool reads_jump;
    bool jump_seen;
    SwordLine stance;
} AIDuelMemory;

typedef struct AIController
{
    bool enabled;
    AIDifficulty difficulty;
    u32 random_state;
    AIPerceptionMemory perception;
    AITravelMemory travel;
    AIDuelMemory duel;
} AIController;

bool ai_init(AIController *ai);
void ai_shutdown(AIController *ai);

void ai_set_difficulty(AIController *ai, AIDifficulty difficulty);
void ai_set_seed(AIController *ai, u32 seed);

PlayerCommand ai_think(AIController *ai, const Arena *arena, const CombatState *combat,
                       i32 self_index, f32 dt);

#endif
