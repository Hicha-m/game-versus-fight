#include <math.h>

#include "combat_internal.h"
#include "utils/utils.h"

#define CROUCH_HOLD_DELAY 0.10f
#define THROW_STANCE_DELAY 0.18f
#define RECOVERY_LOCKED_STUN 0.45f
#define STUN_FRICTION 0.96f
#define PARRY_FRICTION 0.9f
#define DIVE_KICK_DURATION 0.4f
#define DIVE_KICK_SPEED_MULTIPLIER 1.15f
#define MIN_ATTACK_DRIFT 1.0f

static void try_get_up(FighterState *state, const PlayerCommand *cmd)
{
    bool wants_up = cmd->up_pressed || cmd->left_pressed || cmd->right_pressed;
    if (!state->knocked_down || !wants_up || state->stun_timer >= RECOVERY_LOCKED_STUN)
        return;
    state->knocked_down = false;
    state->is_stunned = false;
    state->stun_timer = 0;
}

static void update_stance(FighterState *state, const PlayerCommand *cmd, f32 dt)
{
    state->climbing = cmd->up_held;
    state->crouch_hold_time = cmd->crouch_held ? state->crouch_hold_time + dt : 0;
    state->up_hold_time = cmd->up_held ? state->up_hold_time + dt : 0;
    state->crouching =
        cmd->crouch_held && (state->crouch_hold_time >= CROUCH_HOLD_DELAY || cmd->thrust_pressed);
}

static void update_guard(FighterState *state, const PlayerCommand *cmd)
{
    SwordLine previous = state->sword_line;
    if (cmd->set_sword_line)
        state->sword_line = cmd->target_sword_line;
    if (cmd->up_pressed)
        state->sword_line = clamp(state->sword_line - 1, SWORD_LINE_HIGH, SWORD_LINE_LOW);
    if (cmd->down_pressed)
        state->sword_line = clamp(state->sword_line + 1, SWORD_LINE_HIGH, SWORD_LINE_LOW);
    if (previous != state->sword_line)
        state->guard_changed = true;
    state->throw_ready =
        state->up_hold_time >= THROW_STANCE_DELAY && state->sword_line == SWORD_LINE_HIGH;
}

static bool attack_is_a_throw(const FighterState *state)
{
    return state->throw_ready && state->has_sword;
}

static bool can_dive_kick(const FighterState *state, const PlayerCommand *cmd)
{
    return cmd->thrust_pressed && !state->grounded && state->wall_direction == 0 &&
           !state->is_attacking && !attack_is_a_throw(state);
}

static void start_dive_kick(Fighter *fighter)
{
    FighterState *state = &fighter->state;
    f32 speed = fighter->stats.move_speed * DIVE_KICK_SPEED_MULTIPLIER;
    state->action = FIGHTER_ACTION_DIVE_KICK;
    state->action_time = 0;
    state->action_duration = DIVE_KICK_DURATION;
    state->vel.x = state->facing_right ? speed : -speed;
    state->vel.y = speed;
    state->is_attacking = true;
}

static void slow_down_during_attack(FighterState *state)
{
    state->move_hold_time = 0;
    state->vel.x *= THRUST_MOMENTUM_DAMP_MULTIPLIER;
    if (fabsf(state->vel.x) < MIN_ATTACK_DRIFT)
        state->vel.x = 0;
}

static void refresh_guard_after_run(FighterState *state)
{
    if (state->has_sword && state->sword_line != SWORD_LINE_MID)
        state->guard_changed = true;
}

static void try_start_thrust(Fighter *fighter)
{
    FighterState *state = &fighter->state;
    if (!state->grounded || state->action == FIGHTER_ACTION_ROLL ||
        state->thrust_buffer_timer <= 0 || state->attack_cooldown > 0)
        return;
    f32 lunge = fighter->stats.move_speed * THRUST_LUNGE_SPEED_MULTIPLIER;
    f32 max_speed = fighter->stats.move_speed * THRUST_LUNGE_MAX_MULTIPLIER;
    f32 kept_speed = state->vel.x * THRUST_MOMENTUM_START_MULTIPLIER;
    state->vel.x =
        clampf(kept_speed + (state->facing_right ? lunge : -lunge), -max_speed, max_speed);
    state->move_hold_time = 0;
    state->is_attacking = true;
    state->action =
        state->crouching ? FIGHTER_ACTION_SWEEP : sword_line_to_attack_action(state->sword_line);
    state->action_time = 0;
    state->action_duration = DEFAULT_ATTACK_DURATION * ATTACK_DURATION_MULTIPLIER;
    state->attack_cooldown = DEFAULT_ATTACK_COOLDOWN;
    state->thrust_buffer_timer = 0;
}

static bool slide_while_helpless(FighterState *state)
{
    if (!state->is_stunned && state->parry_recovery_timer <= 0)
        return false;
    state->vel.x *= state->is_stunned ? STUN_FRICTION : PARRY_FRICTION;
    state->move_hold_time = 0;
    return true;
}

bool fighter_is_rolling(const FighterState *state)
{
    return state->action == FIGHTER_ACTION_ROLL && state->action_duration > 0;
}

void fighter_apply_command(Fighter *fighter, const PlayerCommand *cmd, f32 dt)
{
    FighterState *state = &fighter->state;
    if (!state->alive)
        return;
    try_get_up(state, cmd);
    if (slide_while_helpless(state) || fighter_is_rolling(state))
        return;

    bool was_running = state->action == FIGHTER_ACTION_RUN;
    update_stance(state, cmd, dt);
    update_guard(state, cmd);
    if (can_dive_kick(state, cmd))
    {
        start_dive_kick(fighter);
        return;
    }
    if (cmd->thrust_pressed && !attack_is_a_throw(state))
        state->thrust_buffer_timer = THRUST_INPUT_BUFFER_TIME;
    if (state->is_attacking || state->action == FIGHTER_ACTION_THROW)
    {
        slow_down_during_attack(state);
        return;
    }

    bool running = fighter_move_horizontally(fighter, cmd, dt);
    fighter_try_jump(fighter, cmd);
    fighter_try_roll(fighter, cmd);
    if (was_running && !running)
        refresh_guard_after_run(state);
    try_start_thrust(fighter);
}
