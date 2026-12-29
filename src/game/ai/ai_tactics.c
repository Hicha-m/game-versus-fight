#include <math.h>

#include "ai_internal.h"

#define THROW_NEAR 90.0f
#define THROW_FAR 380.0f
#define PARRY_THROW_HEIGHT 24.0f
#define STRIKE_START_GAP 130.0f
#define DISARM_START_GAP 100.0f
#define RETREAT_GAP 90.0f
#define RETREAT_ROOM 64.0f
#define DIVE_START_DISTANCE 240.0f
#define SLIDE_START_GAP 110.0f
#define LEAP_START_DISTANCE 180.0f

typedef bool (*PlanCondition)(const AIContext *ctx);

static bool always(const AIContext *ctx)
{
    (void)ctx;
    return true;
}

static bool can_retreat(const AIContext *ctx)
{
    return ctx->gap < RETREAT_GAP &&
           ai_ground_is_flat(ctx->room, &ctx->self->state, -ctx->toward, RETREAT_ROOM);
}

static bool can_strike(const AIContext *ctx)
{
    return ctx->gap < STRIKE_START_GAP;
}

static bool can_disarm(const AIContext *ctx)
{
    return ctx->gap < DISARM_START_GAP && ai_guard_is_visible(&ctx->enemy) &&
           ai_ground_is_flat(ctx->room, &ctx->self->state, ctx->toward, fmaxf(0, ctx->gap));
}

static bool enemy_would_parry_throw(const AIContext *ctx)
{
    return ai_guard_is_visible(&ctx->enemy) && ctx->enemy.state.sword_line != SWORD_LINE_LOW &&
           ctx->enemy.state.facing_right == (ctx->toward < 0) &&
           fabsf(combat_sword_y(ctx->self) - combat_sword_y(&ctx->enemy)) <= PARRY_THROW_HEIGHT;
}

static bool can_throw(const AIContext *ctx)
{
    return ctx->gap > THROW_NEAR && ctx->gap < THROW_FAR && ctx->self->state.grounded &&
           ai_line_reaches_body(ctx->self, ctx->self->state.sword_line, &ctx->enemy) &&
           !enemy_would_parry_throw(ctx);
}

static bool can_dive(const AIContext *ctx)
{
    return ctx->distance < DIVE_START_DISTANCE &&
           ai_has_jump_room(ctx->room, &ctx->self->state, ctx->toward, ctx->distance);
}

static bool can_slide(const AIContext *ctx)
{
    return ctx->gap < SLIDE_START_GAP && ctx->enemy.state.sword_line == SWORD_LINE_HIGH &&
           ai_ground_is_flat(ctx->room, &ctx->self->state, ctx->toward, fmaxf(0, ctx->gap));
}

static bool can_leap(const AIContext *ctx)
{
    return ctx->is_runner && ctx->enemy_blocks_exit && ctx->distance < LEAP_START_DISTANCE &&
           ai_has_jump_room(ctx->room, &ctx->self->state, ctx->toward, ctx->distance);
}

static f32 plan_weight(const AIContext *ctx, i32 plan)
{
    static const f32 runner_factors[AI_PLAN_COUNT] = {
        [AI_PLAN_HOLD] = 1.0f,   [AI_PLAN_ADVANCE] = 1.0f, [AI_PLAN_RETREAT] = 0.2f,
        [AI_PLAN_STRIKE] = 3.0f, [AI_PLAN_DISARM] = 1.0f,  [AI_PLAN_THROW] = 1.0f,
        [AI_PLAN_DIVE] = 0.0f,   [AI_PLAN_SLIDE] = 1.0f,   [AI_PLAN_LEAP] = 50.0f,
    };
    return ctx->profile->plan_weights[plan] * (ctx->is_runner ? runner_factors[plan] : 1.0f);
}

AIPlan ai_choose_plan(AIContext *ctx)
{
    static const PlanCondition conditions[AI_PLAN_COUNT] = {
        [AI_PLAN_HOLD] = always,         [AI_PLAN_ADVANCE] = always,
        [AI_PLAN_RETREAT] = can_retreat, [AI_PLAN_STRIKE] = can_strike,
        [AI_PLAN_DISARM] = can_disarm,   [AI_PLAN_THROW] = can_throw,
        [AI_PLAN_DIVE] = can_dive,       [AI_PLAN_SLIDE] = can_slide,
        [AI_PLAN_LEAP] = can_leap,
    };
    f32 weights[AI_PLAN_COUNT];
    f32 total = 0;
    for (i32 plan = 0; plan < AI_PLAN_COUNT; plan++)
    {
        weights[plan] = conditions[plan](ctx) ? plan_weight(ctx, plan) : 0;
        total += weights[plan];
    }
    f32 pick = ai_random_between(ctx->ai, 0, total);
    for (i32 plan = 0; plan < AI_PLAN_COUNT; plan++)
    {
        pick -= weights[plan];
        if (pick < 0)
            return (AIPlan)plan;
    }
    return AI_PLAN_ADVANCE;
}

f32 ai_plan_duration(AIContext *ctx, AIPlan plan)
{
    static const f32 beats[AI_PLAN_COUNT] = {
        [AI_PLAN_HOLD] = 1.0f,   [AI_PLAN_ADVANCE] = 1.0f, [AI_PLAN_RETREAT] = 0.8f,
        [AI_PLAN_STRIKE] = 4.0f, [AI_PLAN_DISARM] = 3.0f,  [AI_PLAN_THROW] = 1.0f,
        [AI_PLAN_DIVE] = 3.0f,   [AI_PLAN_SLIDE] = 4.0f,   [AI_PLAN_LEAP] = 3.0f,
    };
    return ctx->profile->beat_time * beats[plan] * ai_random_between(ctx->ai, 0.7f, 1.4f);
}
