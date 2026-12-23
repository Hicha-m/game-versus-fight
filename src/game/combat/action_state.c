#include "combat_internal.h"

FighterAction sword_line_to_attack_action(SwordLine line)
{
    switch (line)
    {
    case SWORD_LINE_HIGH:
        return FIGHTER_ACTION_ATTACK_HIGH;
    case SWORD_LINE_LOW:
        return FIGHTER_ACTION_ATTACK_LOW;
    default:
        return FIGHTER_ACTION_ATTACK_MID;
    }
}

static bool is_special_attack(FighterAction action)
{
    return action == FIGHTER_ACTION_DIVE_KICK || action == FIGHTER_ACTION_SWEEP;
}

static bool is_uninterrupted_action(const FighterState *state)
{
    return state->action_duration > 0 &&
           (state->action == FIGHTER_ACTION_ROLL || state->action == FIGHTER_ACTION_THROW);
}

static FighterAction movement_action(const FighterState *state)
{
    if (state->crouching && state->grounded)
        return FIGHTER_ACTION_CROUCH;
    if (state->wall_direction && !state->grounded)
        return FIGHTER_ACTION_WALL_SLIDE;
    if (!state->grounded)
        return state->vel.y < 0 ? FIGHTER_ACTION_JUMP : FIGHTER_ACTION_FALL;
    return state->move_hold_time >= RUN_HOLSTER_DELAY ? FIGHTER_ACTION_RUN : FIGHTER_ACTION_IDLE;
}

static FighterAction resolve_action(const FighterState *state)
{
    if (!state->alive)
        return FIGHTER_ACTION_DEAD;
    if (state->is_stunned)
        return state->knocked_down ? FIGHTER_ACTION_KNOCKED_DOWN : FIGHTER_ACTION_STUN;
    if (state->is_attacking)
        return is_special_attack(state->action) ? state->action
                                                : sword_line_to_attack_action(state->sword_line);
    if (is_uninterrupted_action(state))
        return state->action;
    return movement_action(state);
}

void fighter_sync_action(Fighter *fighter)
{
    FighterState *state = &fighter->state;
    state->action = resolve_action(state);
    if (!state->alive || state->is_stunned)
        state->is_attacking = false;
    if (!state->alive)
        state->is_stunned = false;
    if (state->action != state->animated_action)
        state->animation_time = 0;
    state->animated_action = state->action;
    if (!state->alive && state->grounded && state->corpse_landing_time < 0)
        state->corpse_landing_time = state->animation_time;
}
