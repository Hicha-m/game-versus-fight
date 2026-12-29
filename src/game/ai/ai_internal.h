#ifndef AI_INTERNAL_H
#define AI_INTERNAL_H

#include "game/ai/ai.h"

typedef struct AIProfile
{
    f32 reaction_time;
    f32 beat_time;
    f32 guard_step_time;
    f32 windup_time;
    f32 range_error;
    f32 mistake_rate;
    f32 counter_rate;
    f32 shadow_rate;
    f32 dodge_rate;
    f32 intercept_rate;
    bool expects_respawn;
    f32 plan_weights[AI_PLAN_COUNT];
} AIProfile;

typedef struct AIContext
{
    AIController *ai;
    const AIProfile *profile;
    const CombatState *combat;
    const Room *room;
    const Fighter *self;
    Fighter enemy;
    i32 self_index;
    i32 exit_direction;
    i32 toward;
    f32 distance;
    f32 gap;
    f32 dt;
    bool enemy_present;
    bool is_runner;
    bool enemy_blocks_exit;
} AIContext;

const AIProfile *ai_profile_for(AIDifficulty difficulty);

f32 ai_random_unit(AIController *ai);
f32 ai_random_between(AIController *ai, f32 low, f32 high);
bool ai_chance(AIController *ai, f32 probability);

void ai_observe(AIController *ai, const Arena *arena, const CombatState *combat, i32 self_index);
AIContext ai_build_context(AIController *ai, const Arena *arena, const CombatState *combat,
                           i32 self_index, f32 dt);
const ThrownSword *ai_visible_threat(const AIContext *ctx);

bool ai_can_stand(const Room *room, i32 column, i32 row);
i32 ai_feet_row(const FighterState *state);
bool ai_ground_is_flat(const Room *room, const FighterState *state, i32 direction, f32 distance);
bool ai_has_jump_room(const Room *room, const FighterState *state, i32 direction, f32 distance);
bool ai_footing_is_failing(const Room *room, const FighterState *state);

AIWaypoint ai_find_waypoint(const Room *room, const FighterState *from, Vec2 goal);

PlayerCommand ai_walk_command(i32 direction);
PlayerCommand ai_travel(AIContext *ctx, Vec2 goal);
PlayerCommand ai_step(AIContext *ctx, i32 direction);
PlayerCommand ai_run_to_exit(AIContext *ctx);

bool ai_line_reaches_body(const Fighter *attacker, SwordLine line, const Fighter *target);
bool ai_line_is_guarded(const Fighter *attacker, SwordLine line, const Fighter *target);
bool ai_line_is_open(const AIContext *ctx, SwordLine line);
bool ai_guard_is_visible(const Fighter *fighter);
SwordLine ai_matching_line(const AIContext *ctx);
SwordLine ai_open_line(AIContext *ctx);
bool ai_move_guard(AIContext *ctx, PlayerCommand *cmd, SwordLine desired);

AIPlan ai_choose_plan(AIContext *ctx);
f32 ai_plan_duration(AIContext *ctx, AIPlan plan);
PlayerCommand ai_perform_plan(AIContext *ctx, AIPlan plan);
PlayerCommand ai_thrust_command(const AIContext *ctx);
bool ai_can_attack(const Fighter *fighter);
bool ai_dive_connects(const AIContext *ctx);

PlayerCommand ai_duel(AIContext *ctx);
PlayerCommand ai_fight_unarmed(AIContext *ctx);
bool ai_evade_throw(AIContext *ctx, PlayerCommand *cmd);
bool ai_recover_sword(AIContext *ctx, PlayerCommand *cmd);
PlayerCommand ai_pursue_objective(AIContext *ctx);

#endif
