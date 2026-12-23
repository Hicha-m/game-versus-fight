#include "room_assembler.h"
#include "room_canvas.h"
#include "terrain_piece.h"

#define MAX_PIECES 128
#define MAX_GROUND_LEVEL 3
#define MAX_LINK_WIDTH 7
#define MAX_DUEL_WIDTH 26
#define VISIBLE_LEVELS (GROUND_BASE_ROW - TOP_VISIBLE_ROW + 1)

typedef struct Assembly
{
    Room *room;
    const RoomRecipe *recipe;
    ArenaRandom *random;
    JumpLimits limits;
    i32 width;
    i32 level;
    bool used[MAX_PIECES];
} Assembly;

static bool piece_matches(const Assembly *assembly, i32 index, PieceRole role)
{
    const TerrainPiece *piece = terrain_piece_at(index);
    const RoomRecipe *recipe = assembly->recipe;
    if (piece->role != role || !(piece->themes & (1u << recipe->theme)))
        return false;
    if (role != PIECE_OBSTACLE)
        return true;
    if (assembly->used[index])
        return false;
    if (recipe->corridor)
        return piece->fits_corridor;
    return piece->tier >= recipe->min_tier && piece->tier <= recipe->max_tier;
}

static i32 collect_candidates(const Assembly *assembly, PieceRole role, i32 *candidates)
{
    i32 count = 0;
    for (i32 index = 0; index < terrain_piece_count(); index++)
        if (piece_matches(assembly, index, role))
            candidates[count++] = index;
    return count;
}

static bool shape_fits(const Assembly *assembly, const PieceShape *shape, i32 width_limit)
{
    i32 base_level = assembly->level - shape->entry_level;
    return assembly->width + shape->width <= width_limit && base_level >= 0 &&
           base_level + shape->height <= VISIBLE_LEVELS &&
           base_level + shape->exit_level <= MAX_GROUND_LEVEL &&
           piece_shape_fits_jump(shape, assembly->limits);
}

static void append_shape(Assembly *assembly, const PieceShape *shape)
{
    i32 base_level = assembly->level - shape->entry_level;
    room_stamp_shape(assembly->room, shape, assembly->width, base_level);
    assembly->width += shape->width;
    assembly->level = base_level + shape->exit_level;
}

static bool choose_orientation(Assembly *assembly, PieceShape *shape, i32 width_limit)
{
    if (arena_random_range(assembly->random, 0, 1))
        piece_shape_flip(shape);
    if (shape_fits(assembly, shape, width_limit))
        return true;
    piece_shape_flip(shape);
    return shape_fits(assembly, shape, width_limit);
}

static bool choose_shape(Assembly *assembly, PieceRole role, i32 width_limit, PieceShape *shape)
{
    i32 candidates[MAX_PIECES];
    i32 count = collect_candidates(assembly, role, candidates);
    i32 first = arena_random_range(assembly->random, 0, count - 1);
    for (i32 i = 0; i < count; i++)
    {
        i32 index = candidates[(first + i) % count];
        const TerrainPiece *piece = terrain_piece_at(index);
        i32 stretch = arena_random_range(assembly->random, 0, piece->max_stretch);
        if (!piece_shape_from_rows(shape, piece->rows, piece->stretch_columns, stretch))
            continue;
        bool fits = role == PIECE_DUEL_HALF ? shape_fits(assembly, shape, width_limit)
                                            : choose_orientation(assembly, shape, width_limit);
        if (!fits)
            continue;
        assembly->used[index] = true;
        return true;
    }
    return false;
}

static void append_piece(Assembly *assembly, PieceRole role, i32 width_limit)
{
    PieceShape shape;
    if (choose_shape(assembly, role, width_limit, &shape))
        append_shape(assembly, &shape);
}

static void append_obstacles(Assembly *assembly, i32 count, i32 width_limit)
{
    for (i32 i = 0; i < count; i++)
    {
        append_piece(assembly, PIECE_OBSTACLE, width_limit - MAX_LINK_WIDTH);
        append_piece(assembly, PIECE_LINK, width_limit);
    }
}

static Assembly begin_assembly(Room *room, const RoomRecipe *recipe, ArenaRandom *random)
{
    room_clear(room, recipe->theme);
    Assembly assembly = {
        .room = room, .recipe = recipe, .random = random, .limits = jump_limits_from_player()};
    append_piece(&assembly, PIECE_LINK, ROOM_MAX_WIDTH_TILES);
    return assembly;
}

void room_assemble_symmetric(Room *room, const RoomRecipe *recipe, ArenaRandom *random)
{
    i32 half_limit = ROOM_MAX_WIDTH_TILES / 2;
    Assembly assembly = begin_assembly(room, recipe, random);
    append_obstacles(&assembly, recipe->obstacle_count, half_limit - MAX_DUEL_WIDTH / 2);
    append_piece(&assembly, PIECE_DUEL_HALF, half_limit);
    room_unfold_left_half(room, assembly.width);
    room_finish(room, 2 * assembly.width, assembly.width);
}

void room_assemble_one_way(Room *room, const RoomRecipe *recipe, ArenaRandom *random)
{
    Assembly assembly = begin_assembly(room, recipe, random);
    i32 before_duel = (recipe->obstacle_count + arena_random_range(random, 0, 1)) / 2;
    append_obstacles(&assembly, before_duel,
                     ROOM_MAX_WIDTH_TILES - MAX_DUEL_WIDTH - MAX_LINK_WIDTH);
    PieceShape duel_half;
    choose_shape(&assembly, PIECE_DUEL_HALF, ROOM_MAX_WIDTH_TILES, &duel_half);
    append_shape(&assembly, &duel_half);
    i32 duel_center = assembly.width;
    piece_shape_flip(&duel_half);
    append_shape(&assembly, &duel_half);
    append_piece(&assembly, PIECE_LINK, ROOM_MAX_WIDTH_TILES);
    append_obstacles(&assembly, recipe->obstacle_count - before_duel, ROOM_MAX_WIDTH_TILES);
    room_finish(room, assembly.width, duel_center);
}
