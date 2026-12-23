#ifndef ROOM_ASSEMBLER_H
#define ROOM_ASSEMBLER_H

#include "arena_random.h"
#include "game/arena/arena.h"

typedef struct RoomRecipe
{
    ArenaTheme theme;
    bool corridor;
    i32 obstacle_count;
    i32 min_tier;
    i32 max_tier;
} RoomRecipe;

void room_assemble_symmetric(Room *room, const RoomRecipe *recipe, ArenaRandom *random);
void room_assemble_one_way(Room *room, const RoomRecipe *recipe, ArenaRandom *random);

#endif
