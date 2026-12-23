#include <math.h>
#include <stdlib.h>

#include "ai_internal.h"

#define BODY_MARGIN 3.0f
#define SAME_LINE_TOLERANCE 6.0f
#define LINE_COUNT 3

static f32 blade_height(const Fighter *fighter, SwordLine line)
{
    Fighter posed = *fighter;
    posed.state.sword_line = line;
    return combat_sword_y(&posed);
}

static f32 body_top(const FighterState *state)
{
    bool is_low = state->crouching || state->knocked_down || state->action == FIGHTER_ACTION_ROLL;
    return state->pos.y + (is_low ? PLAYER_HEIGHT * 0.5f : 0);
}

bool ai_line_reaches_body(const Fighter *attacker, SwordLine line, const Fighter *target)
{
    f32 height = blade_height(attacker, line);
    return height >= body_top(&target->state) + BODY_MARGIN &&
           height <= target->state.pos.y + PLAYER_HEIGHT - BODY_MARGIN;
}

bool ai_guard_is_visible(const Fighter *fighter)
{
    return combat_sword_reach(fighter) > 0 && fighter->state.parry_recovery_timer <= 0;
}

bool ai_line_is_guarded(const Fighter *attacker, SwordLine line, const Fighter *target)
{
    bool faces_attacker =
        target->state.facing_right == (attacker->state.pos.x > target->state.pos.x);
    return faces_attacker && ai_guard_is_visible(target) &&
           fabsf(blade_height(attacker, line) - combat_sword_y(target)) <= SAME_LINE_TOLERANCE;
}

bool ai_line_is_open(const AIContext *ctx, SwordLine line)
{
    return ai_line_reaches_body(ctx->self, line, &ctx->enemy) &&
           !ai_line_is_guarded(ctx->self, line, &ctx->enemy);
}

SwordLine ai_matching_line(const AIContext *ctx)
{
    f32 enemy_height = combat_sword_y(&ctx->enemy);
    SwordLine best = SWORD_LINE_HIGH;
    for (i32 line = SWORD_LINE_MID; line < LINE_COUNT; line++)
        if (fabsf(blade_height(ctx->self, (SwordLine)line) - enemy_height) <
            fabsf(blade_height(ctx->self, best) - enemy_height))
            best = (SwordLine)line;
    return best;
}

SwordLine ai_open_line(AIContext *ctx)
{
    SwordLine current = ctx->self->state.sword_line;
    if (ai_line_is_open(ctx, current))
        return current;
    bool tries_high_first = ctx->ai->duel.stance == SWORD_LINE_HIGH;
    SwordLine best = current;
    i32 best_steps = LINE_COUNT;
    for (i32 i = 0; i < LINE_COUNT; i++)
    {
        SwordLine line = (SwordLine)(tries_high_first ? i : LINE_COUNT - 1 - i);
        i32 steps = abs((i32)line - (i32)current);
        if (!ai_line_is_open(ctx, line) || steps >= best_steps)
            continue;
        best = line;
        best_steps = steps;
    }
    return best;
}

bool ai_move_guard(AIContext *ctx, PlayerCommand *cmd, SwordLine desired)
{
    AIDuelMemory *duel = &ctx->ai->duel;
    SwordLine current = ctx->self->state.sword_line;
    if (current == desired)
        return true;
    if (duel->guard_timer > 0 || ctx->self->state.is_attacking)
        return false;
    cmd->up_pressed = desired < current;
    cmd->down_pressed = desired > current;
    duel->guard_timer = ctx->profile->guard_step_time;
    duel->windup_timer = ctx->profile->windup_time;
    return false;
}
