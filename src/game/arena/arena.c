#include <string.h>

#include "game/arena/arena.h"
#include "utils/utils.h"

#define MAX_DIFFICULTY 10

bool arena_init(Arena *arena)
{
    if (!arena)
        return false;
    memset(arena, 0, sizeof(*arena));
    arena->room_count = ROOM_COUNT;
    arena->current_room = ROOM_COUNT / 2;
    return true;
}

void arena_shutdown(Arena *arena)
{
    (void)arena;
}

ArenaOptions arena_options_default(void)
{
    return (ArenaOptions){.mode = ARENA_MODE_DEFAULT};
}

ArenaOptions arena_options_procedural(u32 seed, i32 difficulty)
{
    return (ArenaOptions){.mode = ARENA_MODE_PROCEDURAL,
                          .seed = seed,
                          .difficulty = clamp(difficulty, 0, MAX_DIFFICULTY)};
}

ArenaOptions arena_options_corridor(u32 seed)
{
    return (ArenaOptions){.mode = ARENA_MODE_CORRIDOR, .seed = seed};
}

const Room *arena_get_room_const(const Arena *arena, i32 room_index)
{
    if (!arena || room_index < 0 || room_index >= arena->room_count)
        return NULL;
    return &arena->rooms[room_index];
}

const Room *arena_get_current_room_const(const Arena *arena)
{
    return arena ? arena_get_room_const(arena, arena->current_room) : NULL;
}

Room *arena_get_current_room(Arena *arena)
{
    return (Room *)arena_get_current_room_const(arena);
}

i32 arena_middle_room_index(const Arena *arena)
{
    return arena && arena->room_count > 0 ? arena->room_count / 2 : 0;
}

bool arena_set_middle_room(Arena *arena)
{
    if (!arena || arena->room_count <= 0)
        return false;
    arena->current_room = arena_middle_room_index(arena);
    return true;
}

TileType room_get_tile(const Room *room, i32 tx, i32 ty)
{
    if (!room || tx < 0 || tx >= room->width_tiles || ty < 0 || ty >= room->height_tiles)
        return TILE_EMPTY;
    return room->tiles[ty][tx];
}

bool arena_can_transition_left(const Arena *arena, const Vec2 *player_pos)
{
    const Room *room = arena_get_current_room_const(arena);
    return room && player_pos && arena->current_room > 0 &&
           player_pos->x <= room->transition.left_trigger_x;
}

bool arena_can_transition_right(const Arena *arena, const Vec2 *player_pos)
{
    const Room *room = arena_get_current_room_const(arena);
    return room && player_pos && arena->current_room < arena->room_count - 1 &&
           player_pos->x + PLAYER_WIDTH >= room->transition.right_trigger_x;
}

bool arena_transition_left(Arena *arena)
{
    if (!arena || arena->current_room <= 0)
        return false;
    arena->current_room--;
    return true;
}

bool arena_transition_right(Arena *arena)
{
    if (!arena || arena->current_room >= arena->room_count - 1)
        return false;
    arena->current_room++;
    return true;
}
