#include <math.h>

#include "combat_internal.h"

#define GROUND_SWORD_FALL_SPEED 180.0f
#define PICKUP_RANGE_X 32.0f
#define PICKUP_RANGE_Y 48.0f

static f32 squared_distance(Vec2 first, Vec2 second)
{
    f32 dx = first.x - second.x, dy = first.y - second.y;
    return dx * dx + dy * dy;
}

static GroundSword *slot_for_sword_at(CombatState *combat, Vec2 pos)
{
    GroundSword *farthest = &combat->ground_swords[0];
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        GroundSword *sword = &combat->ground_swords[i];
        if (!sword->active)
            return sword;
        if (squared_distance(sword->pos, pos) > squared_distance(farthest->pos, pos))
            farthest = sword;
    }
    return farthest;
}

void combat_drop_sword(CombatState *combat, Vec2 pos)
{
    *slot_for_sword_at(combat, pos) = (GroundSword){true, pos};
}

static bool is_lost(const GroundSword *sword, const Room *room)
{
    i32 column = (i32)((sword->pos.x + PLAYER_WIDTH / 2) / TILE_SIZE);
    i32 row = (i32)((sword->pos.y + PLAYER_HEIGHT) / TILE_SIZE);
    return row >= room->height_tiles || room_get_tile(room, column, row) == TILE_HAZARD;
}

static void fall_to_ground(GroundSword *sword, const Room *room, f32 dt)
{
    f32 next_y = sword->pos.y + GROUND_SWORD_FALL_SPEED * dt;
    room_find_landing(room, sword->pos.x, sword->pos.y, next_y, &next_y);
    sword->pos.y = next_y;
    if (is_lost(sword, room))
        sword->active = false;
}

static bool can_pick_up(const FighterState *state, const PlayerCommand *cmd,
                        const GroundSword *sword)
{
    bool reaching_down =
        cmd->down_pressed || cmd->crouch_held || state->action == FIGHTER_ACTION_ROLL;
    return state->alive && !state->has_sword && !state->is_stunned && reaching_down &&
           fabsf(state->pos.x - sword->pos.x) < PICKUP_RANGE_X &&
           fabsf(state->pos.y - sword->pos.y) < PICKUP_RANGE_Y;
}

static void try_pick_up(CombatState *combat, GroundSword *sword,
                        const PlayerCommand *const commands[MAX_PLAYERS])
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        FighterState *state = &combat->fighters[i].state;
        if (!can_pick_up(state, commands[i], sword))
            continue;
        state->has_sword = true;
        sword->active = false;
        return;
    }
}

void combat_update_ground_swords(CombatState *combat, const Room *room,
                                 const PlayerCommand *const commands[MAX_PLAYERS], f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        GroundSword *sword = &combat->ground_swords[i];
        if (!sword->active)
            continue;
        fall_to_ground(sword, room, dt);
        if (sword->active)
            try_pick_up(combat, sword, commands);
    }
}
