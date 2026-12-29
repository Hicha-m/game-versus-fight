#include <string.h>

#include "combat_internal.h"

bool combat_init(CombatState *combat)
{
    if (!combat)
        return false;
    memset(combat, 0, sizeof(*combat));
    combat->runner_index = -1;
    combat->kill_attacker_index = -1;
    combat->kill_victim_index = -1;
    return true;
}

static void apply_default_stats(FighterStats *stats)
{
    if (stats->move_speed > 0)
        return;
    *stats = (FighterStats){.move_speed = PLAYER_MOVE_SPEED,
                            .jump_speed = PLAYER_JUMP_SPEED,
                            .gravity = PLAYER_GRAVITY,
                            .max_fall_speed = PLAYER_MAX_FALL_SPEED};
}

void combat_reset_round(CombatState *combat, const Arena *arena)
{
    const Room *room = arena_get_current_room_const(arena);
    if (!combat || !room)
        return;

    Fighter fighters[MAX_PLAYERS];
    memcpy(fighters, combat->fighters, sizeof(fighters));
    combat_init(combat);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        combat->fighters[i] = fighters[i];
        apply_default_stats(&combat->fighters[i].stats);
        fighter_reset_state(&combat->fighters[i]);
        fighter_place_at_spawn(&combat->fighters[i], room, i);
    }
}

static void apply_commands(CombatState *combat, const PlayerCommand *const commands[MAX_PLAYERS],
                           f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        Fighter *fighter = &combat->fighters[i];
        fighter_update_timers(fighter, dt);
        bool was_attacking = fighter->state.is_attacking;
        fighter->state.is_parrying = false;
        fighter_apply_command(fighter, commands[i], dt);
        if (!was_attacking && fighter->state.is_attacking)
            combat_emit(combat, COMBAT_EVENT_ATTACK, i, 1 - i);
        combat_try_spawn_throw(combat, i, commands[i]);
    }
}

static void move_fighters(CombatState *combat, const Room *room, f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        fighter_apply_gravity(&combat->fighters[i], dt);
        fighter_integrate_velocity(&combat->fighters[i], dt);
        fighter_resolve_world_collision(&combat->fighters[i], room, dt);
    }
}

void combat_step(CombatState *combat, Arena *arena, const PlayerCommand *p1_cmd,
                 const PlayerCommand *p2_cmd, f32 dt)
{
    const Room *room = arena_get_current_room(arena);
    if (!combat || !room || !p1_cmd || !p2_cmd)
        return;

    const PlayerCommand *const commands[MAX_PLAYERS] = {p1_cmd, p2_cmd};
    combat->event_count = 0;
    combat->kill_happened = false;
    apply_commands(combat, commands, dt);

    bool alive_before[MAX_PLAYERS] = {combat->fighters[0].state.alive,
                                      combat->fighters[1].state.alive};
    move_fighters(combat, room, dt);
    combat_separate_bodies(combat, room);
    combat_update_ground_swords(combat, room, commands, dt);
    combat_update_thrown_sword_physics(combat, room, dt);

    combat_resolve_thrown_sword_hits(combat);
    combat_resolve_attacks(combat);
    combat_check_fall_deaths(combat, room);
    combat_record_missing_deaths(combat, alive_before);

    combat_update_respawns(combat, room, dt);
    combat_update_kill_focus(combat, dt);
    combat_check_trailing_death(combat, room);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        fighter_sync_action(&combat->fighters[i]);
}
