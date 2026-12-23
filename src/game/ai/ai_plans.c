#include <math.h>

#include "ai_internal.h"

#define SAFE_GAP_MATCHED 24.0f
#define SAFE_GAP_EXPOSED 56.0f
#define DISARM_GAP 33.0f
#define DIVE_SPEED (PLAYER_MOVE_SPEED * 1.15f)
#define DIVE_FALL_SPEED (DIVE_SPEED * 1.25f)
#define DIVE_LIMIT_TIME 0.22f
#define DIVE_CONTACT_REACH 30.0f
#define DIVE_MIN_HEIGHT 24.0f
#define DIVE_JUMP_NEAR 100.0f
#define DIVE_JUMP_FAR 210.0f
#define LEAP_NEAR 70.0f
#define LEAP_FAR 135.0f
#define ROLL_NEAR 14.0f
#define ROLL_FAR 72.0f
#define SWEEP_DISTANCE 40.0f

typedef PlayerCommand (*PlanStep)(AIContext *ctx);

bool ai_can_attack(const Fighter *fighter)
{
    return fighter->state.attack_cooldown <= 0 && !fighter->state.is_attacking &&
           fighter->state.parry_recovery_timer <= 0 &&
           fighter->state.action != FIGHTER_ACTION_THROW &&
           fighter->state.action != FIGHTER_ACTION_ROLL;
}

PlayerCommand ai_thrust_command(const AIContext *ctx)
{
    PlayerCommand cmd = ai_walk_command(ctx->toward);
    cmd.thrust_pressed = true;
    return cmd;
}

static bool is_facing_enemy(const AIContext *ctx)
{
    return ctx->self->state.facing_right == (ctx->toward > 0);
}

static PlayerCommand face_enemy(const AIContext *ctx)
{
    return ai_walk_command(is_facing_enemy(ctx) ? 0 : ctx->toward);
}

static void tend_guard(AIContext *ctx, PlayerCommand *cmd)
{
    const AIDuelMemory *duel = &ctx->ai->duel;
    bool shadow = duel->shadows_guard && ai_guard_is_visible(&ctx->enemy);
    ai_move_guard(ctx, cmd, shadow ? ai_matching_line(ctx) : duel->stance);
}

static PlayerCommand close_in(AIContext *ctx, f32 wanted_gap)
{
    bool exposed = ai_guard_is_visible(&ctx->enemy) &&
                   !ai_line_is_guarded(ctx->self, ctx->self->state.sword_line, &ctx->enemy);
    f32 limit = fmaxf(wanted_gap, exposed ? SAFE_GAP_EXPOSED : SAFE_GAP_MATCHED);
    if (ctx->gap <= limit)
        return face_enemy(ctx);
    if (!ai_ground_is_flat(ctx->room, &ctx->self->state, ctx->toward, fminf(ctx->gap, 40.0f)))
        return ai_travel(ctx, ctx->enemy.state.pos);
    return ai_step(ctx, ctx->toward);
}

static PlayerCommand hold(AIContext *ctx)
{
    PlayerCommand cmd = face_enemy(ctx);
    tend_guard(ctx, &cmd);
    return cmd;
}

static PlayerCommand advance(AIContext *ctx)
{
    PlayerCommand cmd = close_in(ctx, ctx->ai->duel.strike_gap);
    tend_guard(ctx, &cmd);
    return cmd;
}

static PlayerCommand retreat(AIContext *ctx)
{
    PlayerCommand cmd = ai_step(ctx, -ctx->toward);
    if (ctx->ai->duel.plan_timer < 2 * ctx->dt)
        cmd = ai_walk_command(ctx->toward);
    tend_guard(ctx, &cmd);
    return cmd;
}

static PlayerCommand parry(AIContext *ctx)
{
    PlayerCommand cmd = face_enemy(ctx);
    ai_move_guard(ctx, &cmd, ai_matching_line(ctx));
    return cmd;
}

static PlayerCommand strike(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    if (ctx->gap > duel->strike_gap && !duel->strike_announced)
        return advance(ctx);
    duel->strike_announced = true;
    if (ctx->enemy.state.is_attacking && ai_guard_is_visible(&ctx->enemy))
        return parry(ctx);

    PlayerCommand cmd = close_in(ctx, duel->strike_gap);
    bool line_ready = ai_move_guard(ctx, &cmd, ai_open_line(ctx));
    if (!line_ready || duel->windup_timer > 0 || !ai_can_attack(ctx->self) ||
        ctx->gap > duel->strike_gap)
        return cmd;
    duel->plan_timer = 0;
    return ai_thrust_command(ctx);
}

static PlayerCommand disarm(AIContext *ctx)
{
    PlayerCommand cmd = {0};
    SwordLine matching = ai_matching_line(ctx);
    if (ctx->gap > DISARM_GAP)
    {
        cmd = ai_step(ctx, ctx->toward);
        if (ctx->self->state.sword_line == matching)
            ai_move_guard(ctx, &cmd,
                          matching == SWORD_LINE_MID ? ctx->ai->duel.stance : SWORD_LINE_MID);
        return cmd;
    }
    if (ai_move_guard(ctx, &cmd, matching))
        ctx->ai->duel.plan_timer = 0;
    return cmd;
}

static PlayerCommand throw_sword(AIContext *ctx)
{
    PlayerCommand cmd = ai_walk_command(ctx->toward);
    cmd.up_held = true;
    cmd.throw_pressed = is_facing_enemy(ctx);
    if (cmd.throw_pressed)
        ctx->ai->duel.plan_timer = 0;
    return cmd;
}

static PlayerCommand jump_at_enemy(const AIContext *ctx)
{
    PlayerCommand cmd = ai_walk_command(ctx->toward);
    cmd.jump_pressed = true;
    return cmd;
}

static PlayerCommand dive(AIContext *ctx)
{
    if (ctx->distance > DIVE_JUMP_FAR)
        return ai_step(ctx, ctx->toward);
    if (ctx->distance < DIVE_JUMP_NEAR)
        return ai_step(ctx, -ctx->toward);
    return jump_at_enemy(ctx);
}

static PlayerCommand leap(AIContext *ctx)
{
    if (ctx->distance > LEAP_FAR)
        return advance(ctx);
    if (ctx->distance < LEAP_NEAR)
        return strike(ctx);
    return jump_at_enemy(ctx);
}

static bool slide_is_doomed(const AIContext *ctx)
{
    return ai_guard_is_visible(&ctx->enemy) && ctx->enemy.state.sword_line == SWORD_LINE_LOW;
}

static PlayerCommand slide(AIContext *ctx)
{
    if (slide_is_doomed(ctx))
        return hold(ctx);
    PlayerCommand cmd = ai_walk_command(ctx->toward);
    if (ctx->self->state.action != FIGHTER_ACTION_ROLL && ctx->distance <= SWEEP_DISTANCE)
    {
        cmd.crouch_held = true;
        cmd.thrust_pressed = ai_can_attack(ctx->self);
        return cmd;
    }
    if (ctx->gap > ROLL_FAR)
        return ai_step(ctx, ctx->toward);
    if (ctx->gap < ROLL_NEAR)
        return face_enemy(ctx);
    cmd.crouch_held = true;
    cmd.roll_pressed = cmd.down_pressed = ctx->self->state.action != FIGHTER_ACTION_ROLL;
    return cmd;
}

bool ai_dive_connects(const AIContext *ctx)
{
    const FighterState *state = &ctx->self->state;
    f32 height = ctx->enemy.state.pos.y - state->pos.y;
    f32 across_time = (ctx->distance - DIVE_CONTACT_REACH) / DIVE_SPEED;
    f32 fall_time = (height - DIVE_CONTACT_REACH) / DIVE_FALL_SPEED;
    return !state->grounded && state->wall_direction == 0 && ai_can_attack(ctx->self) &&
           is_facing_enemy(ctx) && height > DIVE_MIN_HEIGHT && across_time < DIVE_LIMIT_TIME &&
           fall_time < DIVE_LIMIT_TIME &&
           ai_ground_is_flat(ctx->room, &ctx->enemy.state, ctx->toward, TILE_SIZE);
}

PlayerCommand ai_perform_plan(AIContext *ctx, AIPlan plan)
{
    static const PlanStep steps[AI_PLAN_COUNT] = {
        [AI_PLAN_HOLD] = hold,     [AI_PLAN_ADVANCE] = advance, [AI_PLAN_RETREAT] = retreat,
        [AI_PLAN_STRIKE] = strike, [AI_PLAN_DISARM] = disarm,   [AI_PLAN_THROW] = throw_sword,
        [AI_PLAN_DIVE] = dive,     [AI_PLAN_SLIDE] = slide,     [AI_PLAN_LEAP] = leap,
    };
    return steps[plan](ctx);
}
