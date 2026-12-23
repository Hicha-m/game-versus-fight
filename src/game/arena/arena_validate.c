#include <math.h>

#include "game/arena/arena.h"

static i32 tile_index(f32 position)
{
    return (i32)floorf(position / TILE_SIZE);
}

static bool body_is_inside(const Room *room, Vec2 body)
{
    return body.x >= 0 && body.y >= 0 && body.x + PLAYER_WIDTH <= room->width_tiles * TILE_SIZE &&
           body.y + PLAYER_HEIGHT < room->height_tiles * TILE_SIZE;
}

static bool body_is_free(const Room *room, Vec2 body)
{
    i32 last_row = tile_index(body.y + PLAYER_HEIGHT - 0.01f);
    i32 last_column = tile_index(body.x + PLAYER_WIDTH - 0.01f);
    for (i32 row = tile_index(body.y); row <= last_row; row++)
        for (i32 column = tile_index(body.x); column <= last_column; column++)
        {
            TileType tile = room_get_tile(room, column, row);
            if (tile == TILE_SOLID || tile == TILE_HAZARD)
                return false;
        }
    return true;
}

static bool body_is_supported(const Room *room, Vec2 body)
{
    i32 row = tile_index(body.y + PLAYER_HEIGHT + 0.01f);
    TileType support = room_get_tile(room, tile_index(body.x), row);
    return support == TILE_SOLID || support == TILE_PLATFORM || support == TILE_CLOUD;
}

static bool spawn_is_valid(const Room *room, Vec2 spawn)
{
    return body_is_inside(room, spawn) && body_is_free(room, spawn) &&
           body_is_supported(room, spawn);
}

bool room_validate_spawns(const Room *room)
{
    if (!room || room->width_tiles <= 0 || room->width_tiles > ROOM_MAX_WIDTH_TILES ||
        room->height_tiles != ROOM_HEIGHT_TILES)
        return false;
    Vec2 attacker = room->spawns.attacker_spawn;
    Vec2 defender = room->spawns.defender_spawn;
    bool apart = fabsf(attacker.x - defender.x) >= PLAYER_WIDTH ||
                 fabsf(attacker.y - defender.y) >= PLAYER_HEIGHT;
    return apart && spawn_is_valid(room, attacker) && spawn_is_valid(room, defender);
}
