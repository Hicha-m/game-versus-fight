#include "game/arena/arena.h"
#include "handmade_rooms.h"
#include "room_assembler.h"
#include "room_canvas.h"
#include "utils/utils.h"

#define EASIEST_TIER 1
#define HARDEST_TIER 4
#define TIER_SPREAD 2
#define DIFFICULTY_PER_TIER 4
#define DIFFICULTY_PER_ROOM 2
#define OBSTACLE_FRACTION 16
#define CENTER_DISTANCE (ROOM_COUNT / 2)

typedef struct ObstacleBudget
{
    i32 base_fraction;
    i32 fraction_per_difficulty;
    i32 corridor_count;
} ObstacleBudget;

static const ObstacleBudget OBSTACLE_BUDGETS[CENTER_DISTANCE + 1] = {
    {16, 2, 2},
    {36, 2, 4},
    {46, 2, 5},
};

static RoomRecipe recipe_for(const ArenaOptions *options, i32 distance, ArenaRandom *random)
{
    const ObstacleBudget *budget = &OBSTACLE_BUDGETS[distance];
    RoomRecipe recipe = {.theme = options->theme,
                         .corridor = options->mode == ARENA_MODE_CORRIDOR,
                         .obstacle_count = budget->corridor_count};
    if (recipe.corridor)
        return recipe;
    i32 hardness = options->difficulty + distance * DIFFICULTY_PER_ROOM;
    i32 fraction = budget->base_fraction + options->difficulty * budget->fraction_per_difficulty +
                   arena_random_range(random, 0, OBSTACLE_FRACTION - 1);
    recipe.max_tier =
        clamp(EASIEST_TIER + hardness / DIFFICULTY_PER_TIER, EASIEST_TIER, HARDEST_TIER);
    recipe.min_tier = clamp(recipe.max_tier - TIER_SPREAD, EASIEST_TIER, HARDEST_TIER);
    recipe.obstacle_count = fraction / OBSTACLE_FRACTION;
    return recipe;
}

static void assemble_room(Room *room, const ArenaOptions *options, i32 distance, i32 attempt)
{
    u32 parts[] = {options->seed, (u32)options->mode, (u32)options->theme, (u32)options->difficulty,
                   (u32)distance, (u32)attempt};
    ArenaRandom random = arena_random_from_parts(parts, (i32)(sizeof(parts) / sizeof(parts[0])));
    RoomRecipe recipe = recipe_for(options, distance, &random);
    if (distance == 0)
        room_assemble_symmetric(room, &recipe, &random);
    else
        room_assemble_one_way(room, &recipe, &random);
}

static void label_room(Arena *arena, i32 index)
{
    arena->rooms[index].type = (RoomType)index;
    arena->rooms[index].direction =
        index <= CENTER_DISTANCE ? ROOM_DIR_LEFT_TO_RIGHT : ROOM_DIR_RIGHT_TO_LEFT;
}

void arena_build_room_pair(Arena *arena, const ArenaOptions *options, i32 distance_from_center,
                           i32 attempt)
{
    i32 left = CENTER_DISTANCE - distance_from_center;
    i32 right = CENTER_DISTANCE + distance_from_center;
    if (options->mode == ARENA_MODE_DEFAULT)
        handmade_room_build(&arena->rooms[left], options->theme, distance_from_center);
    else
        assemble_room(&arena->rooms[left], options, distance_from_center, attempt);
    if (left != right)
        room_copy_mirrored(&arena->rooms[left], &arena->rooms[right]);
    label_room(arena, left);
    label_room(arena, right);
}

static bool options_are_valid(const ArenaOptions *options)
{
    return options->theme >= ARENA_THEME_CASTLE && options->theme <= ARENA_THEME_CLOUDS &&
           options->mode >= ARENA_MODE_DEFAULT && options->mode <= ARENA_MODE_CORRIDOR;
}

bool arena_init_with_options(Arena *arena, const ArenaOptions *options)
{
    if (!arena || !options || !options_are_valid(options) || !arena_init(arena))
        return false;
    for (i32 distance = 0; distance <= CENTER_DISTANCE; distance++)
        arena_build_room_pair(arena, options, distance, 0);
    return true;
}

void arena_build_default(Arena *arena)
{
    ArenaOptions options = arena_options_default();
    arena_init_with_options(arena, &options);
}
