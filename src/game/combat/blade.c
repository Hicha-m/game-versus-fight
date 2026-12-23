#include <math.h>

#include "combat_internal.h"

#define BLADE_EXTENSION_SPAN 0.15f
#define LOW_GUARD_EXTRA_REACH 6.0f
#define HIGH_BLADE_OFFSET 8.0f
#define LOW_BLADE_OFFSET 10.0f
#define BODY_BLADE_MARGIN 3.0f

static f32 attack_progress(const FighterState *state)
{
    return state->action_duration > 0 ? state->action_time / state->action_duration : 0.5f;
}

static bool blade_is_put_away(const FighterState *state)
{
    return !state->has_sword || !state->alive || state->is_stunned || !state->grounded ||
           state->crouching || state->throw_ready || state->action == FIGHTER_ACTION_RUN ||
           state->action == FIGHTER_ACTION_ROLL || state->action == FIGHTER_ACTION_THROW ||
           state->action == FIGHTER_ACTION_DIVE_KICK;
}

bool blade_is_striking(const Fighter *fighter)
{
    f32 progress = attack_progress(&fighter->state);
    return fighter->state.is_attacking && progress >= ATTACK_CONTACT_START_RATIO &&
           progress <= ATTACK_CONTACT_END_RATIO;
}

f32 combat_sword_reach(const Fighter *fighter)
{
    const FighterState *state = &fighter->state;
    if (blade_is_put_away(state))
        return 0;
    if (!state->is_attacking)
        return SWORD_BODY_REACH_X +
               (state->sword_line == SWORD_LINE_LOW ? LOW_GUARD_EXTRA_REACH : 0);
    if (!blade_is_striking(fighter))
        return SWORD_BODY_REACH_X;
    f32 extension =
        fminf(1.0f, (attack_progress(state) - ATTACK_CONTACT_START_RATIO) / BLADE_EXTENSION_SPAN);
    return SWORD_BODY_REACH_X +
           (SWORD_THRUST_RANGE_X * ATTACK_RANGE_ARMED_MULTIPLIER - SWORD_BODY_REACH_X) * extension;
}

f32 combat_sword_y(const Fighter *fighter)
{
    if (fighter->state.sword_line == SWORD_LINE_HIGH)
        return fighter->state.pos.y + HIGH_BLADE_OFFSET;
    if (fighter->state.sword_line == SWORD_LINE_LOW)
        return fighter->state.pos.y + PLAYER_HEIGHT - LOW_BLADE_OFFSET;
    return fighter->state.pos.y + PLAYER_HEIGHT * 0.5f;
}

bool blade_is_lethal(const Fighter *fighter)
{
    return combat_sword_reach(fighter) > 0 && fighter->state.parry_recovery_timer <= 0;
}

bool blades_on_same_line(const Fighter *first, const Fighter *second)
{
    return fabsf(combat_sword_y(first) - combat_sword_y(second)) <= SAME_LINE_TOLERANCE;
}

bool blade_touches_body(const Fighter *owner, const Fighter *target)
{
    RectF body = fighter_get_body_rect(target);
    f32 blade_y = combat_sword_y(owner);
    if (blade_y < body.y + BODY_BLADE_MARGIN || blade_y > body.y + body.h - BODY_BLADE_MARGIN)
        return false;

    f32 reach = combat_sword_reach(owner);
    f32 hand_x = owner->state.pos.x + (owner->state.facing_right ? PLAYER_WIDTH : 0);
    f32 blade_left = owner->state.facing_right ? hand_x : hand_x - reach;
    f32 blade_right = owner->state.facing_right ? hand_x + reach : hand_x;
    return blade_right >= body.x && blade_left <= body.x + body.w;
}
