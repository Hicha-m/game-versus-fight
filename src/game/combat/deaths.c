#include <math.h>

#include "combat_internal.h"

#define OFF_SCREEN_MARGIN 64.0f
#define VISIBLE_WIDTH (WINDOW_WIDTH / 2)
#define NO_ATTACKER -1

void combat_emit(CombatState *combat, CombatEventType type, i32 actor, i32 target)
{
    if (combat->event_count < COMBAT_MAX_EVENTS)
        combat->events[combat->event_count++] = (CombatEvent){type, actor, target};
}

void combat_record_kill(CombatState *combat, i32 attacker, i32 victim, bool progress)
{
    FighterState *state = &combat->fighters[victim].state;
    if (state->has_sword)
        combat_drop_sword(combat, state->pos);
    state->has_sword = false;
    state->alive = false;
    state->is_attacking = false;
    state->is_stunned = false;
    state->animation_time = 0;
    state->corpse_landing_time = CORPSE_IN_THE_AIR;
    state->action = FIGHTER_ACTION_DEAD;
    state->vel = (Vec2){0, 0};

    combat_emit(combat, COMBAT_EVENT_DEATH, attacker, victim);
    combat->kill_happened = true;
    combat->kill_attacker_index = attacker;
    combat->kill_victim_index = victim;
    combat->kill_counts_for_progress = progress;
    combat->kill_attacker_timer = 0;
}

void combat_check_fall_deaths(CombatState *combat, const Room *room)
{
    f32 death_y = (f32)(room->height_tiles * TILE_SIZE - PLAYER_HEIGHT);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        const FighterState *state = &combat->fighters[i].state;
        if (state->alive && state->pos.y > death_y)
            combat_record_kill(combat, NO_ATTACKER, i, false);
    }
}

static bool has_death_event(const CombatState *combat, i32 victim)
{
    for (i32 i = 0; i < combat->event_count; i++)
        if (combat->events[i].type == COMBAT_EVENT_DEATH && combat->events[i].target == victim)
            return true;
    return false;
}

void combat_record_missing_deaths(CombatState *combat, const bool alive_before[MAX_PLAYERS])
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (alive_before[i] && !combat->fighters[i].state.alive && !has_death_event(combat, i))
            combat_record_kill(combat, NO_ATTACKER, i, false);
}

void combat_check_trailing_death(CombatState *combat, const Room *room)
{
    i32 runner = combat->runner_index;
    if (runner < 0)
        return;
    const FighterState *leading = &combat->fighters[runner].state;
    const FighterState *trailing = &combat->fighters[1 - runner].state;
    if (!leading->alive || !trailing->alive)
        return;

    f32 max_view_left = fmaxf(0, room->width_tiles * TILE_SIZE - VISIBLE_WIDTH);
    f32 view_left = leading->pos.x + PLAYER_WIDTH / 2 - VISIBLE_WIDTH / 2;
    view_left = fminf(max_view_left, fmaxf(0, view_left));
    bool left_behind = runner == 0
                           ? trailing->pos.x + PLAYER_WIDTH < view_left - OFF_SCREEN_MARGIN
                           : trailing->pos.x > view_left + VISIBLE_WIDTH + OFF_SCREEN_MARGIN;
    if (left_behind)
        combat_record_kill(combat, NO_ATTACKER, 1 - runner, false);
}

void combat_update_kill_focus(CombatState *combat, f32 dt)
{
    i32 attacker = combat->kill_attacker_index;
    if (attacker < 0)
        return;
    combat->kill_attacker_timer += dt;
    if (combat->kill_attacker_timer <= CAMERA_KILL_PRIORITY_WINDOW &&
        combat->fighters[attacker].state.alive)
        return;
    combat->kill_attacker_index = -1;
    combat->kill_attacker_timer = 0;
}
