#include <math.h>
#include <string.h>

#include "combat_internal.h"

#define RESPAWN_INVINCIBILITY 0.25f
#define RESPAWN_DISTANCE_FROM_RUNNER 220.0f
#define RESPAWN_ROOM_MARGIN 32.0f

void fighter_reset_state(Fighter *fighter)
{
    memset(&fighter->state, 0, sizeof(fighter->state));
    fighter->state.alive = true;
    fighter->state.grounded = true;
    fighter->state.has_sword = true;
    fighter->state.sword_line = SWORD_LINE_MID;
    fighter->state.action = FIGHTER_ACTION_IDLE;
    fighter->state.coyote_time = DEFAULT_COYOTE_TIME;
}

void fighter_place_at_spawn(Fighter *fighter, const Room *room, i32 fighter_index)
{
    bool is_attacker = fighter_index == 0;
    fighter->state.pos = is_attacker ? room->spawns.attacker_spawn : room->spawns.defender_spawn;
    fighter->state.facing_right = is_attacker;
}

static void place_ahead_of_runner(CombatState *combat, const Room *room, i32 fighter_index)
{
    i32 runner = combat->runner_index;
    FighterState *state = &combat->fighters[fighter_index].state;
    f32 distance = runner == 0 ? RESPAWN_DISTANCE_FROM_RUNNER : -RESPAWN_DISTANCE_FROM_RUNNER;
    f32 max_x = room->width_tiles * TILE_SIZE - PLAYER_WIDTH - RESPAWN_ROOM_MARGIN;
    f32 x = combat->fighters[runner].state.pos.x + distance;
    combat_safe_spawn(room, fmaxf(RESPAWN_ROOM_MARGIN, fminf(x, max_x)), &state->pos);
    state->facing_right = runner != 0;
}

static void respawn_fighter(CombatState *combat, const Room *room, i32 fighter_index)
{
    Fighter *fighter = &combat->fighters[fighter_index];
    fighter_reset_state(fighter);
    fighter->state.invincibility_timer = RESPAWN_INVINCIBILITY;
    fighter_place_at_spawn(fighter, room, fighter_index);
    if (combat->runner_index >= 0 && combat->runner_index != fighter_index)
        place_ahead_of_runner(combat, room, fighter_index);
}

void combat_update_respawns(CombatState *combat, const Room *room, f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        if (combat->fighters[i].state.alive)
        {
            combat->respawn_timers[i] = 0;
            continue;
        }
        combat->respawn_timers[i] += dt;
        if (combat->respawn_timers[i] < DEFAULT_RESPAWN_DELAY)
            continue;
        respawn_fighter(combat, room, i);
        combat->respawn_timers[i] = 0;
    }
}
