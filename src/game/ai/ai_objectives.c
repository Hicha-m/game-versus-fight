#include <math.h>
#include <stddef.h>

#include "ai_internal.h"

#define PICKUP_DISTANCE_X 26.0f
#define PICKUP_DISTANCE_Y 44.0f
#define SWORD_DETOUR 80.0f
#define SAFE_PICKUP_GAP 150.0f
#define DODGE_TIME 0.20f
#define PARRY_TIME 0.45f
#define PARRY_THROW_HEIGHT 24.0f
#define BRACE_TIME 0.35f
#define RESPAWN_CLEARANCE 180.0f
#define PATROL_RADIUS 60.0f

static bool sword_is_reachable(const Room *room, const GroundSword *sword)
{
    i32 column = (i32)((sword->pos.x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
    i32 row = (i32)((sword->pos.y + PLAYER_HEIGHT + 4.0f) / TILE_SIZE);
    return sword->active && ai_can_stand(room, column, row);
}

static const GroundSword *nearest_sword(const AIContext *ctx)
{
    const GroundSword *nearest = NULL;
    f32 nearest_distance = 0;
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        const GroundSword *sword = &ctx->combat->ground_swords[i];
        f32 distance = fabsf(sword->pos.x - ctx->self->state.pos.x);
        if (!sword_is_reachable(ctx->room, sword) || (nearest && distance >= nearest_distance))
            continue;
        nearest = sword;
        nearest_distance = distance;
    }
    return nearest;
}

static bool sword_is_worth_it(const AIContext *ctx, const GroundSword *sword)
{
    f32 offset = sword->pos.x - ctx->self->state.pos.x;
    bool enemy_is_away = !ctx->enemy_present || ctx->gap > SAFE_PICKUP_GAP;
    if (ctx->is_runner && !ctx->enemy_blocks_exit)
        return fabsf(offset) < SWORD_DETOUR;
    if (enemy_is_away || !ctx->enemy.state.has_sword)
        return true;
    bool behind_enemy = offset * (f32)ctx->toward > ctx->distance;
    return fabsf(offset) < ctx->distance && !behind_enemy;
}

bool ai_recover_sword(AIContext *ctx, PlayerCommand *cmd)
{
    const GroundSword *sword = nearest_sword(ctx);
    if (ctx->self->state.has_sword || !sword || !sword_is_worth_it(ctx, sword))
        return false;
    bool in_reach = fabsf(sword->pos.x - ctx->self->state.pos.x) < PICKUP_DISTANCE_X &&
                    fabsf(sword->pos.y - ctx->self->state.pos.y) < PICKUP_DISTANCE_Y;
    if (!in_reach)
    {
        *cmd = ai_travel(ctx, sword->pos);
        return true;
    }
    *cmd = ai_walk_command(0);
    cmd->down_pressed = cmd->crouch_held = true;
    return true;
}

static bool guard_stops_throw(const Fighter *self, const ThrownSword *sword)
{
    return ai_guard_is_visible(self) && self->state.sword_line != SWORD_LINE_LOW &&
           self->state.facing_right == (sword->vel.x < 0) &&
           fabsf(combat_sword_y(self) - sword->pos.y) < PARRY_THROW_HEIGHT;
}

static PlayerCommand raise_guard_against(AIContext *ctx, const ThrownSword *sword)
{
    i32 toward_sword = sword->vel.x < 0 ? 1 : -1;
    bool facing = ctx->self->state.facing_right == (toward_sword > 0);
    PlayerCommand cmd = ai_walk_command(facing ? 0 : toward_sword);
    ai_move_guard(ctx, &cmd, SWORD_LINE_MID);
    return cmd;
}

bool ai_evade_throw(AIContext *ctx, PlayerCommand *cmd)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    const ThrownSword *sword = ai_visible_threat(ctx);
    if (!sword)
    {
        duel->throw_seen = false;
        return false;
    }
    if (!duel->throw_seen)
        duel->dodges_throw = ai_chance(ctx->ai, ctx->profile->dodge_rate);
    duel->throw_seen = true;

    f32 body_center = ctx->self->state.pos.x + PLAYER_WIDTH * 0.5f;
    f32 impact_time = fabsf(body_center - sword->pos.x) / THROW_PROJECTILE_SPEED_X;
    if (!duel->dodges_throw || !ctx->self->state.grounded || impact_time > PARRY_TIME)
        return false;
    if (guard_stops_throw(ctx->self, sword))
    {
        *cmd = ai_walk_command(0);
        return true;
    }
    if (impact_time < DODGE_TIME)
    {
        *cmd = ai_walk_command(0);
        cmd->jump_pressed = true;
        return true;
    }
    if (!ctx->self->state.has_sword)
        return false;
    *cmd = raise_guard_against(ctx, sword);
    return true;
}

static PlayerCommand patrol(AIContext *ctx)
{
    f32 center = (f32)(ctx->room->width_tiles * TILE_SIZE) * 0.5f;
    f32 offset = ctx->self->state.pos.x - center;
    bool keeps_right =
        ctx->self->state.facing_right ? offset < PATROL_RADIUS : offset < -PATROL_RADIUS;
    Vec2 goal = {center + (keeps_right ? 2 : -2) * PATROL_RADIUS, ctx->self->state.pos.y};
    return ai_travel(ctx, goal);
}

static bool should_brace_for_respawn(const AIContext *ctx)
{
    i32 foe = 1 - ctx->self_index;
    if (!ctx->profile->expects_respawn || ctx->combat->fighters[foe].state.alive ||
        !ctx->self->state.grounded)
        return false;
    f32 x = ctx->self->state.pos.x;
    f32 width = (f32)(ctx->room->width_tiles * TILE_SIZE);
    f32 to_exit = ctx->exit_direction > 0 ? width - PLAYER_WIDTH - x : x;
    f32 time_left = DEFAULT_RESPAWN_DELAY - ctx->combat->respawn_timers[foe];
    bool too_late_to_escape = to_exit > time_left * PLAYER_MOVE_SPEED;
    return too_late_to_escape && (time_left < BRACE_TIME || to_exit < RESPAWN_CLEARANCE);
}

PlayerCommand ai_pursue_objective(AIContext *ctx)
{
    PlayerCommand cmd;
    if (ai_evade_throw(ctx, &cmd) || ai_recover_sword(ctx, &cmd))
        return cmd;
    if (ctx->is_runner && ctx->self->state.has_sword && should_brace_for_respawn(ctx))
        return ai_walk_command(0);
    if (ctx->is_runner && !ctx->enemy_blocks_exit)
        return ai_run_to_exit(ctx);
    if (!ctx->enemy_present)
        return patrol(ctx);
    return ctx->self->state.has_sword ? ai_duel(ctx) : ai_fight_unarmed(ctx);
}
