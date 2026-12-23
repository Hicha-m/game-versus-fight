#include "combat_internal.h"
#include <math.h>

bool combat_room_traversable(const Room *room)
{
    if (!room || room->width_tiles < 2 || room->width_tiles > ROOM_MAX_WIDTH_TILES ||
        room->height_tiles != ROOM_HEIGHT_TILES)
        return false;
    for (i32 direction = -1; direction <= 1; direction += 2)
    {
        Fighter f = {0};
        f.state.alive = true;
        f.state.grounded = true;
        f.stats = (FighterStats){PLAYER_MOVE_SPEED, PLAYER_JUMP_SPEED, PLAYER_GRAVITY,
                                 PLAYER_MAX_FALL_SPEED};
        if (!combat_safe_spawn(room,
                               direction > 0 ? 0 : room->width_tiles * TILE_SIZE - PLAYER_WIDTH,
                               &f.state.pos))
            return false;
        if (room_body_hits(room, f.state.pos.x, f.state.pos.y))
            return false;
        bool reached = false;
        for (i32 tick = 0; tick < 1800; tick++)
        {
            f32 ahead = f.state.pos.x + PLAYER_WIDTH / 2 + direction * 48;
            i32 tx = (i32)floorf(ahead / TILE_SIZE);
            i32 floor = (i32)floorf((f.state.pos.y + PLAYER_HEIGHT + 4) / TILE_SIZE);
            TileType below = room_get_tile(room, tx, floor);
            bool obstacle = room_body_hits(room, f.state.pos.x + direction * 20, f.state.pos.y);
            PlayerCommand cmd = {0};
            cmd.right_pressed = direction > 0;
            cmd.left_pressed = direction < 0;
            cmd.jump_pressed =
                f.state.grounded && (obstacle || below == TILE_EMPTY || below == TILE_HAZARD);
            fighter_update_timers(&f, FIXED_DT);
            fighter_apply_command(&f, &cmd, FIXED_DT);
            fighter_apply_gravity(&f, FIXED_DT);
            fighter_integrate_velocity(&f, FIXED_DT);
            fighter_resolve_world_collision(&f, room, FIXED_DT);
            if (!f.state.alive || f.state.pos.y > room->height_tiles * TILE_SIZE)
                return false;
            if (direction > 0 ? f.state.pos.x + PLAYER_WIDTH >= room->transition.right_trigger_x
                              : f.state.pos.x <= room->transition.left_trigger_x)
            {
                reached = true;
                break;
            }
        }
        if (!reached)
            return false;
    }
    return true;
}

bool combat_safe_spawn(const Room *room, f32 desired_x, Vec2 *out)
{
    if (!room || !out)
        return false;
    i32 center = (i32)(desired_x / TILE_SIZE);
    for (i32 offset = 0; offset < room->width_tiles; offset++)
        for (i32 sign = -1; sign <= 1; sign += 2)
        {
            i32 x = center + sign * offset;
            if (x < 0 || x >= room->width_tiles)
                continue;
            for (i32 row = room->height_tiles - 1; row >= 2; row--)
            {
                TileType floor = room_get_tile(room, x, row);
                Vec2 pos = {(f32)(x * TILE_SIZE), (f32)(row * TILE_SIZE) - PLAYER_HEIGHT};
                if ((floor == TILE_SOLID || floor == TILE_PLATFORM || floor == TILE_CLOUD) &&
                    !room_body_hits(room, pos.x, pos.y))
                {
                    bool hazard = false;
                    for (i32 y = row - 2; y < row; y++)
                        if (room_get_tile(room, x, y) == TILE_HAZARD)
                            hazard = true;
                    if (!hazard)
                    {
                        *out = pos;
                        return true;
                    }
                }
            }
        }
    return false;
}
