#include <math.h>

#include "ai_internal.h"

#define THRUST_REACH (SWORD_THRUST_RANGE_X * ATTACK_RANGE_ARMED_MULTIPLIER)
#define APPROACH_GAP 170.0f
#define FENCING_HEIGHT 40.0f
#define FINISH_GAP 46.0f
#define STOMP_DISTANCE 20.0f
#define PUNCH_DISTANCE 34.0f
#define UNARMED_SAFE_DISTANCE 110.0f
#define JUMP_WATCH_DISTANCE 260.0f
#define LANDING_MARGIN 72.0f
#define SWEEP_DISTANCE 38.0f

static bool on_same_level(const AIContext *ctx)
{
    return fabsf(ctx->enemy.state.pos.y - ctx->self->state.pos.y) < FENCING_HEIGHT;
}

static PlayerCommand close_distance(AIContext *ctx)
{
    return ctx->is_runner ? ai_run_to_exit(ctx) : ai_travel(ctx, ctx->enemy.state.pos);
}

static PlayerCommand fly(AIContext *ctx)
{
    bool leaps_over_enemy = ctx->is_runner && ctx->ai->duel.plan == AI_PLAN_LEAP;
    if (!leaps_over_enemy && ctx->profile->plan_weights[AI_PLAN_DIVE] > 0 && ai_dive_connects(ctx))
        return ai_thrust_command(ctx);
    return close_distance(ctx);
}

static PlayerCommand rush(AIContext *ctx)
{
    if (ai_ground_is_flat(ctx->room, &ctx->self->state, ctx->toward, fmaxf(0, ctx->gap)))
        return ai_walk_command(ctx->toward);
    return ai_travel(ctx, ctx->enemy.state.pos);
}

static f32 landing_x(const AIContext *ctx)
{
    const Fighter *enemy = &ctx->enemy;
    f32 height = fmaxf(0, ctx->self->state.pos.y - enemy->state.pos.y);
    f32 fall_speed = enemy->state.vel.y;
    f32 gravity = enemy->stats.gravity;
    f32 time = (sqrtf(fall_speed * fall_speed + 2.0f * gravity * height) - fall_speed) / gravity;
    return enemy->state.pos.x + enemy->state.vel.x * time;
}

static bool anticipates_jump(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    bool enemy_in_flight = !ctx->enemy.state.grounded && ctx->distance < JUMP_WATCH_DISTANCE &&
                           ctx->enemy.state.vel.x != 0;
    if (enemy_in_flight && !duel->jump_seen)
        duel->reads_jump = ai_chance(ctx->ai, ctx->profile->intercept_rate);
    duel->jump_seen = enemy_in_flight;
    return enemy_in_flight && duel->reads_jump;
}

static PlayerCommand meet_landing(AIContext *ctx)
{
    i32 flight_direction = ctx->enemy.state.vel.x > 0 ? 1 : -1;
    f32 spot = landing_x(ctx) + (f32)flight_direction * LANDING_MARGIN;
    f32 offset = spot - ctx->self->state.pos.x;
    if (offset * (f32)flight_direction <= 0)
        return ai_perform_plan(ctx, AI_PLAN_HOLD);
    if (ai_ground_is_flat(ctx->room, &ctx->self->state, flight_direction, LANDING_MARGIN))
        return ai_walk_command(flight_direction);
    return ai_travel(ctx, (Vec2){spot, ctx->self->state.pos.y});
}

static PlayerCommand finish_fallen(AIContext *ctx)
{
    bool armed = ctx->self->state.has_sword;
    PlayerCommand cmd = rush(ctx);
    bool line_ready = !armed || ai_move_guard(ctx, &cmd, SWORD_LINE_LOW);
    bool in_range = armed ? ctx->gap < FINISH_GAP : ctx->distance < STOMP_DISTANCE;
    if (in_range && line_ready && ai_can_attack(ctx->self))
        return ai_thrust_command(ctx);
    return cmd;
}

static bool strike_by_reflex(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    SwordLine line = ctx->self->state.sword_line;
    bool reachable = ctx->gap <= THRUST_REACH && ai_line_reaches_body(ctx->self, line, &ctx->enemy);
    if (!reachable || !ai_can_attack(ctx->self))
        return false;
    if (ctx->enemy.state.parry_recovery_timer > 0)
        return true;
    if (duel->reflex_timer > 0)
        return false;
    duel->reflex_timer = ctx->profile->beat_time;
    if (ai_line_is_open(ctx, line))
        return ai_chance(ctx->ai, ctx->profile->counter_rate);
    return ai_chance(ctx->ai, ctx->profile->mistake_rate);
}

static void start_plan(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    f32 error = ctx->profile->range_error;
    duel->plan = ai_choose_plan(ctx);
    duel->plan_timer = ai_plan_duration(ctx, duel->plan);
    duel->strike_gap = THRUST_REACH + ai_random_between(ctx->ai, -0.5f * error, error);
    duel->strike_announced = false;
    duel->shadows_guard = ai_chance(ctx->ai, ctx->profile->shadow_rate);
    duel->stance = (SwordLine)(ai_random_unit(ctx->ai) * 3.0f);
}

PlayerCommand ai_duel(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    if (!ctx->self->state.grounded)
        return fly(ctx);
    if (ctx->enemy.state.knocked_down && on_same_level(ctx))
        return finish_fallen(ctx);
    if (strike_by_reflex(ctx))
        return ai_thrust_command(ctx);
    if (anticipates_jump(ctx))
        return meet_landing(ctx);
    if (!on_same_level(ctx))
        return close_distance(ctx);
    if (duel->plan_timer <= 0)
        start_plan(ctx);
    if (ctx->gap > APPROACH_GAP && duel->plan != AI_PLAN_THROW)
        return close_distance(ctx);
    if (ai_footing_is_failing(ctx->room, &ctx->self->state))
        duel->plan = AI_PLAN_ADVANCE;
    return ai_perform_plan(ctx, duel->plan);
}

static PlayerCommand box(AIContext *ctx)
{
    if (ctx->distance <= PUNCH_DISTANCE && ai_can_attack(ctx->self))
        return ai_thrust_command(ctx);
    return rush(ctx);
}

static PlayerCommand sneak_under_guard(AIContext *ctx)
{
    PlayerCommand cmd = ai_walk_command(ctx->toward);
    cmd.crouch_held = true;
    cmd.thrust_pressed = ai_can_attack(ctx->self);
    return cmd;
}

PlayerCommand ai_fight_unarmed(AIContext *ctx)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    if (!ctx->self->state.grounded)
        return fly(ctx);
    if (!on_same_level(ctx))
        return ai_travel(ctx, ctx->enemy.state.pos);
    if (ctx->enemy.state.knocked_down)
        return finish_fallen(ctx);
    if (!ctx->enemy.state.has_sword)
        return box(ctx);
    if (ctx->distance <= SWEEP_DISTANCE)
        return sneak_under_guard(ctx);
    if (duel->plan_timer <= 0)
    {
        start_plan(ctx);
        bool slides = ctx->profile->plan_weights[AI_PLAN_SLIDE] > 0 &&
                      ctx->enemy.state.sword_line != SWORD_LINE_LOW;
        duel->plan = slides && ai_chance(ctx->ai, 0.5f) ? AI_PLAN_SLIDE : AI_PLAN_DIVE;
        duel->plan_timer = ai_plan_duration(ctx, duel->plan);
    }
    if (ctx->distance > UNARMED_SAFE_DISTANCE && duel->plan == AI_PLAN_SLIDE)
        return rush(ctx);
    return ai_perform_plan(ctx, duel->plan);
}
