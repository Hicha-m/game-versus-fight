#ifndef COMBAT_H
#define COMBAT_H

#include "core/types.h"
#include "core/constants.h"
#include "game/arena/arena.h"

typedef enum SwordLine
{
    SWORD_LINE_HIGH = 0,
    SWORD_LINE_MID,
    SWORD_LINE_LOW
} SwordLine;

typedef enum FighterAction
{
    FIGHTER_ACTION_IDLE = 0,
    FIGHTER_ACTION_RUN,
    FIGHTER_ACTION_JUMP,
    FIGHTER_ACTION_FALL,
    FIGHTER_ACTION_ATTACK_HIGH,
    FIGHTER_ACTION_ATTACK_MID,
    FIGHTER_ACTION_ATTACK_LOW,
    FIGHTER_ACTION_THROW,
    FIGHTER_ACTION_ROLL,
    FIGHTER_ACTION_STUN,
    FIGHTER_ACTION_DEAD,
    FIGHTER_ACTION_CROUCH,
    FIGHTER_ACTION_DIVE_KICK,
    FIGHTER_ACTION_SWEEP,
    FIGHTER_ACTION_KNOCKED_DOWN,
    FIGHTER_ACTION_WALL_SLIDE
} FighterAction;

typedef enum ControllerType
{
    CONTROLLER_HUMAN = 0,
    CONTROLLER_AI
} ControllerType;

typedef struct PlayerCommand
{
    bool right_pressed;
    bool left_pressed;
    bool up_pressed;
    bool down_pressed;
    bool jump_pressed;
    bool roll_pressed;
    bool thrust_pressed;
    bool throw_pressed;
    SwordLine target_sword_line;
    bool set_sword_line;
    bool crouch_held;
    bool up_held;
} PlayerCommand;

typedef struct FighterStats
{
    f32 move_speed;
    f32 jump_speed;
    f32 gravity;
    f32 max_fall_speed;
} FighterStats;

typedef struct FighterController
{
    ControllerType type;
} FighterController;

typedef struct FighterState
{
    f32 up_hold_time;
    f32 crouch_hold_time;
    bool crouching;
    bool guard_changed;
    bool throw_ready;
    bool knocked_down;
    i32 punch_hits;
    f32 punch_timer;
    i32 wall_direction;
    bool climbing;
    f32 wall_jump_lock;
    f32 animation_time;
    Vec2 pos;
    Vec2 vel;
    bool grounded;
    bool facing_right;

    bool has_sword;
    SwordLine sword_line;

    FighterAction action;
    FighterAction animated_action;
    f32 corpse_landing_time;
    f32 action_time;
    f32 action_duration;

    bool is_attacking;
    bool is_parrying;
    bool is_stunned;

    f32 stun_timer;
    f32 invincibility_timer;
    f32 attack_cooldown;
    f32 parry_recovery_timer;
    f32 coyote_time;
    f32 move_hold_time;
    f32 thrust_buffer_timer;

    bool alive;
} FighterState;

typedef struct Fighter
{
    FighterState state;
    FighterController controller;
    FighterStats stats;
} Fighter;

typedef struct ThrownSword
{
    bool active;
    f32 age;
    i32 owner_index;
    SwordLine line;
    Vec2 pos;
    Vec2 vel;
    f32 rotation_deg;
} ThrownSword;

typedef struct GroundSword
{
    bool active;
    Vec2 pos;
} GroundSword;

typedef enum CombatEventType
{
    COMBAT_EVENT_DEATH,
    COMBAT_EVENT_DISARM,
    COMBAT_EVENT_PARRY,
    COMBAT_EVENT_ATTACK
} CombatEventType;

typedef struct CombatEvent
{
    CombatEventType type;
    i32 actor;
    i32 target;
} CombatEvent;

#define COMBAT_MAX_EVENTS 16

typedef struct CombatState
{
    CombatEvent events[COMBAT_MAX_EVENTS];
    i32 event_count;
    i32 runner_index;
    GroundSword ground_swords[MAX_PLAYERS];
    Fighter fighters[MAX_PLAYERS];
    f32 respawn_timers[MAX_PLAYERS];
    ThrownSword thrown_sword;
    ThrownSword second_thrown_sword;

    bool kill_happened;
    i32 kill_attacker_index;
    i32 kill_victim_index;
    bool kill_counts_for_progress;
    f32 kill_attacker_timer;
} CombatState;

#define ATTACK_CONTACT_START_RATIO 0.2f
#define ATTACK_CONTACT_END_RATIO 0.65f
#define CORPSE_IN_THE_AIR -1.0f

f32 combat_sword_reach(const Fighter *fighter);
f32 combat_sword_y(const Fighter *fighter);
void combat_emit(CombatState *combat, CombatEventType type, i32 actor, i32 target);
void combat_drop_sword(CombatState *combat, Vec2 pos);
bool combat_safe_spawn(const Room *room, f32 desired_x, Vec2 *out);
bool combat_room_traversable(const Room *room);
bool combat_init(CombatState *combat);

void combat_reset_round(CombatState *combat, const Arena *arena);

void combat_step(CombatState *combat, Arena *arena, const PlayerCommand *p1_cmd,
                 const PlayerCommand *p2_cmd, f32 dt);

#endif
