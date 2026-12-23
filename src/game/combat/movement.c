#include <math.h>

#include "combat_internal.h"
#include "utils/utils.h"

#define UNARMED_SPEED_MULTIPLIER 1.12f
#define CROUCH_SPEED_MULTIPLIER 0.3f
#define WALL_JUMP_LOCK_DURATION 0.18f

static f32 facing_speed(const Fighter *fighter)
{
    return fighter->state.facing_right ? fighter->stats.move_speed : -fighter->stats.move_speed;
}

static f32 walking_velocity(const Fighter *fighter, i32 direction)
{
    f32 walk_speed = fighter->stats.move_speed * WALK_STEP_SPEED_MULTIPLIER;
    f32 target = (f32)direction * fighter->stats.move_speed * WALK_STEP_SPEED_MULTIPLIER;
    f32 cap = walk_speed * WALK_STEP_MAX_BOOST_MULTIPLIER;
    f32 blended = clampf(target + fighter->state.vel.x * WALK_STEP_MOMENTUM_BLEND, -cap, cap);
    bool sliding_backwards = direction * blended < 0;
    return sliding_backwards ? target : blended;
}

static void face_movement(FighterState *state, i32 direction, bool running)
{
    bool can_turn = direction != 0 && state->wall_jump_lock <= 0;
    if (can_turn)
        state->facing_right = direction > 0;
    if (state->grounded)
        state->action = can_turn && running ? FIGHTER_ACTION_RUN : FIGHTER_ACTION_IDLE;
}

bool fighter_move_horizontally(Fighter *fighter, const PlayerCommand *cmd, f32 dt)
{
    FighterState *state = &fighter->state;
    i32 direction = (i32)cmd->right_pressed - (i32)cmd->left_pressed;
    state->move_hold_time = state->grounded && direction != 0 ? state->move_hold_time + dt : 0;
    bool running = state->grounded && state->move_hold_time >= RUN_HOLSTER_DELAY;

    state->vel.x = running || !state->grounded ? (f32)direction * fighter->stats.move_speed
                                               : walking_velocity(fighter, direction);
    face_movement(state, direction, running);

    if (state->wall_jump_lock > 0)
        state->vel.x = facing_speed(fighter);
    if (state->crouching && state->grounded)
        state->vel.x *= CROUCH_SPEED_MULTIPLIER;
    if (!state->has_sword)
        state->vel.x *= UNARMED_SPEED_MULTIPLIER;
    return running;
}

static void wall_jump(Fighter *fighter)
{
    FighterState *state = &fighter->state;
    state->facing_right = state->wall_direction < 0;
    state->vel.x = facing_speed(fighter);
    state->vel.y = fighter->stats.jump_speed;
    state->wall_jump_lock = WALL_JUMP_LOCK_DURATION;
    state->wall_direction = 0;
}

void fighter_try_jump(Fighter *fighter, const PlayerCommand *cmd)
{
    FighterState *state = &fighter->state;
    if (!cmd->jump_pressed)
        return;
    if (!state->grounded && state->wall_direction)
    {
        wall_jump(fighter);
        return;
    }
    if (!state->grounded && state->coyote_time <= 0)
        return;
    state->vel.y = fighter->stats.jump_speed;
    state->grounded = false;
    state->coyote_time = 0;
    state->action = FIGHTER_ACTION_JUMP;
}

void fighter_try_roll(Fighter *fighter, const PlayerCommand *cmd)
{
    FighterState *state = &fighter->state;
    bool moving = cmd->right_pressed != cmd->left_pressed;
    bool crouched_while_running =
        cmd->crouch_held && moving && state->move_hold_time >= RUN_HOLSTER_DELAY;
    if (!state->grounded || !(cmd->roll_pressed || crouched_while_running))
        return;
    state->crouching = true;
    state->vel.x = facing_speed(fighter);
    state->action = FIGHTER_ACTION_ROLL;
    state->action_duration = DEFAULT_ROLL_DURATION;
    state->action_time = 0;
}
