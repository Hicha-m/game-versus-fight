#include <math.h>
#include <stddef.h>

#include "ai_internal.h"

#define MOTION_LATENCY 0.08f
#define TELEPORT_DISTANCE 64.0f
#define THREAT_MARGIN 8.0f

static bool enemy_view_is_broken(const AIPerceptionMemory *memory, const FighterState *enemy,
                                 i32 room_index)
{
    return memory->room_index != room_index ||
           fabsf(enemy->pos.x - memory->last_position.x) > TELEPORT_DISTANCE ||
           fabsf(enemy->pos.y - memory->last_position.y) > TELEPORT_DISTANCE;
}

void ai_observe(AIController *ai, const Arena *arena, const CombatState *combat, i32 self_index)
{
    AIPerceptionMemory *memory = &ai->perception;
    const FighterState *enemy = &combat->fighters[1 - self_index].state;
    if (!enemy->alive || enemy_view_is_broken(memory, enemy, arena->current_room))
        memory->count = 0;
    memory->room_index = arena->current_room;
    memory->last_position = enemy->pos;
    if (!enemy->alive)
        return;
    memory->newest = (memory->newest + 1) % AI_HISTORY_SIZE;
    memory->enemy_history[memory->newest] = *enemy;
    if (memory->count < AI_HISTORY_SIZE)
        memory->count++;
}

static const FighterState *remembered_enemy(const AIPerceptionMemory *memory, f32 delay, f32 dt)
{
    i32 age = dt > 0 ? (i32)ceilf(delay / dt) : 0;
    if (age >= memory->count)
        age = memory->count - 1;
    return &memory->enemy_history[(memory->newest - age + AI_HISTORY_SIZE) % AI_HISTORY_SIZE];
}

static Fighter perceive_enemy(const AIController *ai, const AIProfile *profile,
                              const Fighter *actual, f32 dt)
{
    Fighter seen = *actual;
    if (ai->perception.count == 0)
        return seen;
    const FighterState *motion = remembered_enemy(&ai->perception, MOTION_LATENCY, dt);
    seen.state = *remembered_enemy(&ai->perception, profile->reaction_time, dt);
    seen.state.pos = motion->pos;
    seen.state.vel = motion->vel;
    seen.state.grounded = motion->grounded;
    return seen;
}

AIContext ai_build_context(AIController *ai, const Arena *arena, const CombatState *combat,
                           i32 self_index, f32 dt)
{
    const AIProfile *profile = ai_profile_for(ai->difficulty);
    const Fighter *actual_enemy = &combat->fighters[1 - self_index];
    AIContext ctx = {.ai = ai,
                     .profile = profile,
                     .combat = combat,
                     .room = arena_get_current_room_const(arena),
                     .self = &combat->fighters[self_index],
                     .enemy = perceive_enemy(ai, profile, actual_enemy, dt),
                     .self_index = self_index,
                     .exit_direction = self_index == 0 ? 1 : -1,
                     .dt = dt,
                     .enemy_present = actual_enemy->state.alive,
                     .is_runner = combat->runner_index == self_index};
    f32 offset = ctx.enemy.state.pos.x - ctx.self->state.pos.x;
    ctx.toward = offset >= 0 ? 1 : -1;
    ctx.distance = fabsf(offset);
    ctx.gap = ctx.distance - PLAYER_WIDTH;
    ctx.enemy_blocks_exit = ctx.enemy_present && ctx.toward == ctx.exit_direction;
    return ctx;
}

const ThrownSword *ai_visible_threat(const AIContext *ctx)
{
    const ThrownSword *sword =
        ctx->self_index == 0 ? &ctx->combat->second_thrown_sword : &ctx->combat->thrown_sword;
    f32 offset = ctx->self->state.pos.x + PLAYER_WIDTH * 0.5f - sword->pos.x;
    f32 top = ctx->self->state.pos.y - THREAT_MARGIN;
    f32 bottom = ctx->self->state.pos.y + PLAYER_HEIGHT + THREAT_MARGIN;
    bool approaches = offset * sword->vel.x > 0;
    bool at_body_height = sword->pos.y >= top && sword->pos.y <= bottom;
    bool noticed = sword->age >= ctx->profile->reaction_time;
    return sword->active && noticed && approaches && at_body_height ? sword : NULL;
}
