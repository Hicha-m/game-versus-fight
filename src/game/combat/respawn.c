#include <math.h>
#include <string.h>

#include "combat_internal.h"
#include "utils/utils.h"

#define RESPAWN_INVINCIBILITY 0.25f
#define RESPAWN_DISTANCE 220.0f
#define RESPAWN_CLEARANCE 110.0f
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

static bool place_near(FighterState *state, const FighterState *opponent, const Room *room, f32 x)
{
    f32 max_x = room->width_tiles * TILE_SIZE - PLAYER_WIDTH - RESPAWN_ROOM_MARGIN;
    Vec2 pos;
    if (!combat_safe_spawn(room, clampf(x, RESPAWN_ROOM_MARGIN, max_x), &pos) ||
        fabsf(pos.x - opponent->pos.x) < RESPAWN_CLEARANCE)
        return false;
    state->pos = pos;
    return true;
}

static void place_away_from_opponent(FighterState *state, const FighterState *opponent,
                                     const Room *room, i32 fighter_index)
{
    f32 toward_own_side = fighter_index == 0 ? -RESPAWN_DISTANCE : RESPAWN_DISTANCE;
    if (!place_near(state, opponent, room, opponent->pos.x + toward_own_side))
        place_near(state, opponent, room, opponent->pos.x - toward_own_side);
}

static void respawn_fighter(CombatState *combat, const Room *room, i32 fighter_index)
{
    Fighter *fighter = &combat->fighters[fighter_index];
    FighterState *state = &fighter->state;
    const FighterState *opponent = &combat->fighters[1 - fighter_index].state;
    fighter_reset_state(fighter);
    state->invincibility_timer = RESPAWN_INVINCIBILITY;
    fighter_place_at_spawn(fighter, room, fighter_index);
    if (!opponent->alive)
        return;

    bool opponent_runs = combat->runner_index == 1 - fighter_index;
    bool spawn_is_taken = fabsf(state->pos.x - opponent->pos.x) < RESPAWN_CLEARANCE;
    if (opponent_runs || spawn_is_taken)
        place_away_from_opponent(state, opponent, room, fighter_index);
    state->facing_right = state->pos.x < opponent->pos.x;
}

static bool duel_is_over_for_both(const CombatState *combat)
{
    f32 shortest_wait = fminf(combat->respawn_timers[0], combat->respawn_timers[1]);
    return !combat->fighters[0].state.alive && !combat->fighters[1].state.alive &&
           shortest_wait >= DOUBLE_DEATH_RESPAWN_DELAY;
}

void combat_update_respawns(CombatState *combat, const Room *room, f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        combat->respawn_timers[i] =
            combat->fighters[i].state.alive ? 0 : combat->respawn_timers[i] + dt;
    bool both_return = duel_is_over_for_both(combat);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        if (!both_return && combat->respawn_timers[i] < DEFAULT_RESPAWN_DELAY)
            continue;
        respawn_fighter(combat, room, i);
        combat->respawn_timers[i] = 0;
    }
}
