#ifndef COMBAT_INTERNAL_H
#define COMBAT_INTERNAL_H

#include "game/combat/combat.h"

void combat_record_kill(CombatState *combat, i32 attacker, i32 victim, bool progress);
void fighter_sync_action(Fighter *fighter);

void fighter_apply_command(Fighter *fighter, const PlayerCommand *cmd, f32 dt);
void fighter_update_timers(Fighter *fighter, f32 dt);
void fighter_apply_gravity(Fighter *fighter, f32 dt);
void fighter_integrate_velocity(Fighter *fighter, f32 dt);
void fighter_resolve_world_collision(Fighter *fighter, const Room *room, f32 dt);

void combat_try_spawn_throw(CombatState *combat, i32 fighter_index, const PlayerCommand *cmd);
void combat_update_thrown_sword_physics(CombatState *combat, const Room *room, f32 dt);

void combat_resolve_facing(Fighter *left, Fighter *right);
void combat_resolve_attacks(CombatState *combat);
void combat_resolve_thrown_sword_hits(CombatState *combat);
void combat_check_fall_deaths(CombatState *combat, const Room *room);

bool room_body_hits_shape(const Room *room, f32 x, f32 y, f32 height);
bool room_body_hits(const Room *room, f32 x, f32 y);
FighterAction sword_line_to_attack_action(SwordLine line);

RectF fighter_get_body_rect(const Fighter *fighter);
bool fighters_in_attack_range(const Fighter *attacker, const Fighter *defender, bool armed);

#endif
