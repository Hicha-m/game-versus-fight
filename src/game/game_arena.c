#include "game/game.h"
#include "utils/log.h"

bool game_regenerate_arena(Game *game)
{
    if (!game)
    {
        return false;
    }

    arena_shutdown(&game->arena);
    if (!arena_init_with_options(&game->arena, &game->arena_options))
        return false;
    Arena fallback;
    arena_init(&fallback);
    arena_build_default(&fallback);
    for (i32 i = 0; i < game->arena.room_count; i++)
    {
        if (!room_validate_spawns(&game->arena.rooms[i]) ||
            !combat_room_traversable(&game->arena.rooms[i]))
        {
            game->arena.rooms[i] = fallback.rooms[i];
            game->arena.rooms[i].theme = game->arena_options.theme;
            if (!room_validate_spawns(&game->arena.rooms[i]) ||
                !combat_room_traversable(&game->arena.rooms[i]))
                return false;
        }
    }
    log_info("Arena seed=%u difficulty=%d", game->arena_options.seed,
             game->arena_options.difficulty);
    return true;
}
