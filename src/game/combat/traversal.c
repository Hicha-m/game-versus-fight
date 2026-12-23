#include "combat_internal.h"
#include "game/combat/terrain_checks.h"
#include "traversal_internal.h"
#include <math.h>

#define MAX_CROSSING_TICKS 1800
#define GROUND_LOOKAHEAD 48
#define WALL_LOOKAHEAD 20
#define FEET_PROBE_DEPTH 4
#define BODY_ROWS 2

Fighter probe_fighter_at(Vec2 position, bool has_sword)
{
    Fighter probe = {0};
    probe.state.alive = true;
    probe.state.grounded = true;
    probe.state.has_sword = has_sword;
    probe.state.pos = position;
    probe.stats =
        (FighterStats){PLAYER_MOVE_SPEED, PLAYER_JUMP_SPEED, PLAYER_GRAVITY, PLAYER_MAX_FALL_SPEED};
    return probe;
}

bool probe_fighter_step(Fighter *probe, const Room *room, const PlayerCommand *command)
{
    fighter_update_timers(probe, FIXED_DT);
    fighter_apply_command(probe, command, FIXED_DT);
    fighter_apply_gravity(probe, FIXED_DT);
    fighter_integrate_velocity(probe, FIXED_DT);
    fighter_resolve_world_collision(probe, room, FIXED_DT);
    return probe->state.alive &&
           probe->state.pos.y <= room->height_tiles * TILE_SIZE - PLAYER_HEIGHT;
}

bool tile_is_standable(TileType tile)
{
    return tile == TILE_SOLID || tile == TILE_PLATFORM || tile == TILE_CLOUD;
}

static PlayerCommand runner_command(const Fighter *runner, const Room *room, i32 direction)
{
    f32 ahead = runner->state.pos.x + PLAYER_WIDTH / 2 + direction * GROUND_LOOKAHEAD;
    i32 column = (i32)floorf(ahead / TILE_SIZE);
    i32 row = (i32)floorf((runner->state.pos.y + PLAYER_HEIGHT + FEET_PROBE_DEPTH) / TILE_SIZE);
    bool gap = !tile_is_standable(room_get_tile(room, column, row));
    bool wall =
        room_body_hits(room, runner->state.pos.x + direction * WALL_LOOKAHEAD, runner->state.pos.y);
    return (PlayerCommand){.right_pressed = direction > 0,
                           .left_pressed = direction < 0,
                           .jump_pressed = runner->state.grounded && (gap || wall)};
}

static bool has_crossed(const Fighter *runner, const Room *room, i32 direction)
{
    if (direction > 0)
        return runner->state.pos.x + PLAYER_WIDTH >= room->transition.right_trigger_x;
    return runner->state.pos.x <= room->transition.left_trigger_x;
}

static bool can_cross(const Room *room, i32 direction, bool has_sword)
{
    Vec2 start;
    f32 entrance = direction > 0 ? 0 : room->width_tiles * TILE_SIZE - PLAYER_WIDTH;
    if (!combat_safe_spawn(room, entrance, &start))
        return false;
    Fighter runner = probe_fighter_at(start, has_sword);
    for (i32 tick = 0; tick < MAX_CROSSING_TICKS; tick++)
    {
        PlayerCommand command = runner_command(&runner, room, direction);
        if (!probe_fighter_step(&runner, room, &command))
            return false;
        if (has_crossed(&runner, room, direction))
            return true;
    }
    return false;
}

bool combat_room_traversable(const Room *room)
{
    if (!room || room->width_tiles < 2 || room->width_tiles > ROOM_MAX_WIDTH_TILES ||
        room->height_tiles != ROOM_HEIGHT_TILES)
        return false;
    return can_cross(room, 1, true) && can_cross(room, -1, true) && can_cross(room, 1, false) &&
           can_cross(room, -1, false);
}

static bool traversable_without_clouds(const Room *room)
{
    if (room->theme != ARENA_THEME_CLOUDS)
        return true;
    Room collapsed = *room;
    for (i32 row = 0; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < ROOM_MAX_WIDTH_TILES; column++)
            if (collapsed.tiles[row][column] == TILE_CLOUD)
                collapsed.tiles[row][column] = TILE_EMPTY;
    return combat_room_traversable(&collapsed);
}

bool combat_room_playable(const Room *room)
{
    return room_validate_spawns(room) && combat_room_traversable(room) &&
           traversable_without_clouds(room) && combat_room_surfaces_reachable(room);
}

static bool has_free_body_space(const Room *room, i32 column, i32 floor_row)
{
    for (i32 row = floor_row - BODY_ROWS; row < floor_row; row++)
    {
        TileType tile = room_get_tile(room, column, row);
        if (tile == TILE_SOLID || tile == TILE_HAZARD)
            return false;
    }
    return true;
}

static bool find_floor(const Room *room, i32 column, bool accept_clouds, Vec2 *out)
{
    if (column < 0 || column >= room->width_tiles)
        return false;
    for (i32 row = room->height_tiles - 1; row >= BODY_ROWS; row--)
    {
        TileType floor = room_get_tile(room, column, row);
        if (!tile_is_standable(floor) || (floor == TILE_CLOUD && !accept_clouds) ||
            !has_free_body_space(room, column, row))
            continue;
        *out = (Vec2){column * TILE_SIZE + (TILE_SIZE - PLAYER_WIDTH) / 2,
                      row * TILE_SIZE - PLAYER_HEIGHT};
        return true;
    }
    return false;
}

static bool find_nearest_floor(const Room *room, i32 column, bool accept_clouds, Vec2 *out)
{
    i32 toward_center = column < room->width_tiles / 2 ? 1 : -1;
    for (i32 offset = 0; offset < room->width_tiles; offset++)
        if (find_floor(room, column + toward_center * offset, accept_clouds, out) ||
            find_floor(room, column - toward_center * offset, accept_clouds, out))
            return true;
    return false;
}

bool combat_safe_spawn(const Room *room, f32 desired_x, Vec2 *out)
{
    if (!room || !out)
        return false;
    i32 column = (i32)floorf((desired_x + PLAYER_WIDTH / 2) / TILE_SIZE);
    return find_nearest_floor(room, column, false, out) ||
           find_nearest_floor(room, column, true, out);
}
