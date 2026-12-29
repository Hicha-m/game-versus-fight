#ifndef COMBAT_INTERNAL_H
#define COMBAT_INTERNAL_H

#include "game/combat/combat.h"

#define SAME_LINE_TOLERANCE 6.0f

void combat_record_kill(CombatState *combat, i32 attacker, i32 victim, bool progress);
void combat_check_fall_deaths(CombatState *combat, const Room *room);
void combat_check_trailing_death(CombatState *combat, const Room *room);
void combat_record_missing_deaths(CombatState *combat, const bool alive_before[MAX_PLAYERS]);
void combat_update_kill_focus(CombatState *combat, f32 dt);

void fighter_reset_state(Fighter *fighter);
void fighter_place_at_spawn(Fighter *fighter, const Room *room, i32 fighter_index);
void combat_update_respawns(CombatState *combat, const Room *room, f32 dt);

void fighter_sync_action(Fighter *fighter);
FighterAction sword_line_to_attack_action(SwordLine line);

RectF fighter_get_body_rect(const Fighter *fighter);
void fighter_update_timers(Fighter *fighter, f32 dt);
bool fighter_is_rolling(const FighterState *state);
void fighter_apply_command(Fighter *fighter, const PlayerCommand *cmd, f32 dt);

bool fighter_move_horizontally(Fighter *fighter, const PlayerCommand *cmd, f32 dt);
void fighter_try_jump(Fighter *fighter, const PlayerCommand *cmd);
void fighter_try_roll(Fighter *fighter, const PlayerCommand *cmd);

void fighter_apply_gravity(Fighter *fighter, f32 dt);
void fighter_integrate_velocity(Fighter *fighter, f32 dt);
void fighter_resolve_world_collision(Fighter *fighter, const Room *room, f32 dt);
bool room_body_hits_shape(const Room *room, f32 x, f32 y, f32 height);
bool room_body_hits(const Room *room, f32 x, f32 y);
bool room_find_landing(const Room *room, f32 x, f32 from_y, f32 to_y, f32 *landing_y);

bool blade_is_lethal(const Fighter *fighter);
bool blade_is_striking(const Fighter *fighter);
bool blade_touches_body(const Fighter *owner, const Fighter *target);
bool blades_on_same_line(const Fighter *first, const Fighter *second);

void combat_separate_bodies(CombatState *combat, const Room *room);
void combat_resolve_attacks(CombatState *combat);

void combat_try_spawn_throw(CombatState *combat, i32 fighter_index, const PlayerCommand *cmd);
void combat_update_thrown_sword_physics(CombatState *combat, const Room *room, f32 dt);
void combat_resolve_thrown_sword_hits(CombatState *combat);

void combat_update_ground_swords(CombatState *combat, const Room *room,
                                 const PlayerCommand *const commands[MAX_PLAYERS], f32 dt);

#endif
