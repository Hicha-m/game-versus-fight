#include <math.h>

#include "combat_internal.h"
#include "utils/utils.h"

#define FLIGHT_STEP 4.0f
#define OWNER_SAFE_TIME 0.12f
#define DEFLECT_TOLERANCE_Y 24.0f

typedef enum FlightContact
{
    FLIGHT_FREE,
    FLIGHT_STOPPED,
    FLIGHT_LOST
} FlightContact;

static ThrownSword *sword_thrown_by(CombatState *combat, i32 fighter_index)
{
    return fighter_index == 0 ? &combat->thrown_sword : &combat->second_thrown_sword;
}

static bool can_throw(const FighterState *state, const PlayerCommand *cmd)
{
    bool requested = cmd->throw_pressed || (cmd->thrust_pressed && state->throw_ready);
    return requested && state->alive && state->has_sword && !state->is_stunned &&
           !state->is_attacking && !fighter_is_rolling(state) && state->parry_recovery_timer <= 0;
}

void combat_try_spawn_throw(CombatState *combat, i32 fighter_index, const PlayerCommand *cmd)
{
    const Fighter *fighter = &combat->fighters[fighter_index];
    FighterState *state = &combat->fighters[fighter_index].state;
    ThrownSword *sword = sword_thrown_by(combat, fighter_index);
    if (sword->active || !can_throw(state, cmd))
        return;

    bool to_the_right = state->facing_right;
    *sword = (ThrownSword){
        .active = true,
        .owner_index = fighter_index,
        .line = state->sword_line,
        .pos = {state->pos.x + PLAYER_WIDTH / 2, combat_sword_y(fighter)},
        .vel = {to_the_right ? THROW_PROJECTILE_SPEED_X : -THROW_PROJECTILE_SPEED_X, 0},
        .rotation_deg = to_the_right ? 0.0f : 180.0f,
    };

    state->has_sword = false;
    state->action = FIGHTER_ACTION_THROW;
    state->action_time = 0;
    state->action_duration = THROW_ACTION_DURATION;
    state->attack_cooldown = DEFAULT_ATTACK_COOLDOWN;
}

static FlightContact flight_contact(const Room *room, Vec2 before, const ThrownSword *sword)
{
    f32 room_width = (f32)(room->width_tiles * TILE_SIZE);
    i32 row = (i32)floorf(sword->pos.y / TILE_SIZE);
    TileType tile = room_get_tile(room, (i32)floorf(sword->pos.x / TILE_SIZE), row);
    if (tile == TILE_HAZARD || sword->pos.y >= room->height_tiles * TILE_SIZE)
        return FLIGHT_LOST;
    bool outside = sword->pos.x < 0 || sword->pos.x >= room_width || sword->pos.y < 0;
    bool on_platform = tile == TILE_PLATFORM && sword->vel.y >= 0 && before.y <= row * TILE_SIZE;
    return tile == TILE_SOLID || on_platform || outside ? FLIGHT_STOPPED : FLIGHT_FREE;
}

static void drop_after_impact(CombatState *combat, const Room *room, Vec2 impact, bool to_the_right)
{
    f32 max_x = room->width_tiles * TILE_SIZE - PLAYER_WIDTH;
    f32 left = to_the_right ? impact.x - PLAYER_WIDTH : impact.x;
    Vec2 resting = {clampf(left, 0, max_x), fmaxf(0, impact.y) - PLAYER_HEIGHT};
    combat_drop_sword(combat, resting);
}

static void fly(CombatState *combat, const Room *room, ThrownSword *sword, f32 dt)
{
    sword->age += dt;
    sword->rotation_deg += (sword->vel.x >= 0 ? 1 : -1) * THROW_PROJECTILE_SPIN_DPS * dt;
    f32 distance = fmaxf(fabsf(sword->vel.x * dt), fabsf(sword->vel.y * dt));
    i32 steps = (i32)fmaxf(1, ceilf(distance / FLIGHT_STEP));
    for (i32 step = 0; step < steps; step++)
    {
        Vec2 before = sword->pos;
        sword->pos.x += sword->vel.x * dt / steps;
        sword->pos.y += sword->vel.y * dt / steps;
        FlightContact contact = flight_contact(room, before, sword);
        if (contact == FLIGHT_FREE)
            continue;
        if (contact == FLIGHT_STOPPED)
            drop_after_impact(combat, room, before, sword->vel.x > 0);
        sword->active = false;
        return;
    }
}

void combat_update_thrown_sword_physics(CombatState *combat, const Room *room, f32 dt)
{
    if (dt <= 0)
        return;
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (sword_thrown_by(combat, i)->active)
            fly(combat, room, sword_thrown_by(combat, i), dt);
}

static bool sword_overlaps_body(const ThrownSword *sword, const Fighter *target)
{
    RectF body = fighter_get_body_rect(target);
    f32 left = sword->pos.x - THROW_PROJECTILE_WIDTH * 0.5f;
    f32 top = sword->pos.y - THROW_PROJECTILE_HEIGHT * 0.5f;
    return left + THROW_PROJECTILE_WIDTH >= body.x && left <= body.x + body.w &&
           top + THROW_PROJECTILE_HEIGHT >= body.y && top <= body.y + body.h;
}

static bool deflects(const Fighter *target, const ThrownSword *sword)
{
    bool facing_sword = target->state.facing_right ? sword->vel.x < 0 : sword->vel.x > 0;
    return facing_sword && blade_is_lethal(target) && target->state.sword_line != SWORD_LINE_LOW &&
           fabsf(combat_sword_y(target) - sword->pos.y) <= DEFLECT_TOLERANCE_Y;
}

static bool can_be_hit(const Fighter *target, i32 target_index, const ThrownSword *sword)
{
    bool just_thrown_by_target = target_index == sword->owner_index && sword->age < OWNER_SAFE_TIME;
    return !just_thrown_by_target && target->state.alive &&
           target->state.invincibility_timer <= 0 && sword_overlaps_body(sword, target);
}

static void resolve_hits(CombatState *combat, ThrownSword *sword)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        Fighter *target = &combat->fighters[i];
        if (!can_be_hit(target, i, sword))
            continue;
        sword->active = false;
        if (deflects(target, sword))
        {
            target->state.is_parrying = true;
            combat_drop_sword(
                combat, (Vec2){sword->pos.x - PLAYER_WIDTH / 2, sword->pos.y - PLAYER_HEIGHT});
            combat_emit(combat, COMBAT_EVENT_PARRY, i, sword->owner_index);
            return;
        }
        combat_record_kill(combat, sword->owner_index, i, true);
        return;
    }
}

void combat_resolve_thrown_sword_hits(CombatState *combat)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (sword_thrown_by(combat, i)->active)
            resolve_hits(combat, sword_thrown_by(combat, i));
}
