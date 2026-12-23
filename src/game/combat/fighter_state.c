#include <math.h>

#include "combat_internal.h"

static f32 count_down(f32 timer, f32 dt)
{
    return fmaxf(0, timer - dt);
}

static bool has_low_profile(const FighterState *state)
{
    return state->crouching || state->knocked_down || state->action == FIGHTER_ACTION_ROLL;
}

RectF fighter_get_body_rect(const Fighter *fighter)
{
    const FighterState *state = &fighter->state;
    if (has_low_profile(state))
        return (RectF){state->pos.x, state->pos.y + PLAYER_HEIGHT * 0.5f, PLAYER_WIDTH,
                       PLAYER_HEIGHT * 0.5f};
    return (RectF){state->pos.x, state->pos.y, PLAYER_WIDTH, PLAYER_HEIGHT};
}

static void update_stun(FighterState *state, f32 dt)
{
    if (state->stun_timer <= 0)
        return;
    state->stun_timer = count_down(state->stun_timer, dt);
    if (state->stun_timer > 0)
        return;
    state->is_stunned = false;
    state->knocked_down = false;
    state->action = FIGHTER_ACTION_IDLE;
}

static void update_action_progress(FighterState *state, f32 dt)
{
    if (state->action_duration <= 0)
        return;
    state->action_time += dt;
    if (state->action_time < state->action_duration)
        return;

    if (state->action == FIGHTER_ACTION_ROLL && state->has_sword &&
        state->sword_line != SWORD_LINE_MID)
        state->guard_changed = true;
    state->action_time = 0;
    state->action_duration = 0;
    state->is_attacking = false;
    if (state->grounded && !state->is_stunned)
        state->action = FIGHTER_ACTION_IDLE;
}

void fighter_update_timers(Fighter *fighter, f32 dt)
{
    FighterState *state = &fighter->state;
    state->animation_time += dt;
    if (!state->alive)
        return;

    state->guard_changed = false;
    state->wall_jump_lock = count_down(state->wall_jump_lock, dt);
    state->attack_cooldown = count_down(state->attack_cooldown, dt);
    state->parry_recovery_timer = count_down(state->parry_recovery_timer, dt);
    state->invincibility_timer = count_down(state->invincibility_timer, dt);
    state->punch_timer = count_down(state->punch_timer, dt);
    if (state->punch_timer == 0)
        state->punch_hits = 0;
    if (state->action != FIGHTER_ACTION_ROLL)
        state->thrust_buffer_timer = count_down(state->thrust_buffer_timer, dt);
    if (!state->grounded)
        state->coyote_time = count_down(state->coyote_time, dt);

    update_stun(state, dt);
    update_action_progress(state, dt);
}
