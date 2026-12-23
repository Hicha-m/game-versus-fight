#include "game/game.h"
#include "game/combat/terrain_checks.h"
#include "utils/log.h"

#define MAX_GENERATION_ATTEMPTS 8

static bool room_pair_is_playable(const Arena *arena, i32 distance)
{
    i32 middle = arena_middle_room_index(arena);
    return combat_room_playable(&arena->rooms[middle - distance]) &&
           combat_room_playable(&arena->rooms[middle + distance]);
}

static bool secure_room_pair(Arena *arena, const ArenaOptions *options, i32 distance)
{
    if (room_pair_is_playable(arena, distance))
        return true;
    for (i32 attempt = 1; attempt < MAX_GENERATION_ATTEMPTS; attempt++)
    {
        arena_build_room_pair(arena, options, distance, attempt);
        if (room_pair_is_playable(arena, distance))
            return true;
    }
    log_warn("Rooms at distance %d replaced by handmade rooms after %d attempts (seed=%u)",
             distance, MAX_GENERATION_ATTEMPTS, options->seed);
    ArenaOptions handmade = arena_options_default();
    handmade.theme = options->theme;
    arena_build_room_pair(arena, &handmade, distance, 0);
    return room_pair_is_playable(arena, distance);
}

bool game_regenerate_arena(Game *game)
{
    if (!game)
        return false;
    arena_shutdown(&game->arena);
    if (!arena_init_with_options(&game->arena, &game->arena_options))
        return false;
    for (i32 distance = 0; distance <= arena_middle_room_index(&game->arena); distance++)
        if (!secure_room_pair(&game->arena, &game->arena_options, distance))
            return false;
    log_info("Arena seed=%u difficulty=%d", game->arena_options.seed,
             game->arena_options.difficulty);
    return true;
}
