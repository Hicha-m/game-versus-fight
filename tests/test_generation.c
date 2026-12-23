#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/arena/room_canvas.h"
#include "game/arena/terrain_piece.h"
#include "game/combat/terrain_checks.h"
#include "game/game.h"
#include "test_common.h"

#define SEED_COUNT 200
#define DIFFICULTY_COUNT 11
#define THEME_COUNT 4
#define MIDDLE_ROOM (ROOM_COUNT / 2)
#define SIMULATED_SEED_STEP 20
#define MIN_DISTINCT_PERCENT 85
#define SPAWN_CENTER 5

static Arena arena;
static Arena other_arena;

static ArenaOptions procedural_options(i32 theme, i32 difficulty, u32 seed)
{
    ArenaOptions options = arena_options_procedural(seed, difficulty);
    options.theme = (ArenaTheme)theme;
    return options;
}

static bool arena_is_valid(const Arena *candidate)
{
    for (i32 i = 0; i < candidate->room_count; i++)
        if (!combat_room_playable(&candidate->rooms[i]))
            return false;
    return true;
}

static bool rooms_mirror_each_other(const Room *left, const Room *right)
{
    f32 room_width = left->width_tiles * TILE_SIZE;
    if (left->width_tiles != right->width_tiles)
        return false;
    for (i32 row = 0; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < left->width_tiles; column++)
            if (left->tiles[row][column] != right->tiles[row][left->width_tiles - 1 - column])
                return false;
    return left->spawns.attacker_spawn.x + PLAYER_WIDTH + right->spawns.defender_spawn.x ==
               room_width &&
           left->spawns.defender_spawn.x + PLAYER_WIDTH + right->spawns.attacker_spawn.x ==
               room_width &&
           left->spawns.attacker_spawn.y == right->spawns.defender_spawn.y &&
           left->spawns.defender_spawn.y == right->spawns.attacker_spawn.y;
}

static bool spawns_are_fair(const Room *room)
{
    const RoomSpawn *spawns = &room->spawns;
    f32 distance = spawns->defender_spawn.x - spawns->attacker_spawn.x;
    return spawns->attacker_spawn.y == spawns->defender_spawn.y && distance >= 4 * TILE_SIZE &&
           distance <= WINDOW_WIDTH / 2;
}

static bool edges_are_clear(const Room *room)
{
    for (i32 offset = 0; offset < 3; offset++)
        for (i32 row = TOP_VISIBLE_ROW; row < ROOM_HEIGHT_TILES; row++)
            if (room->tiles[row][offset] != room->tiles[row][0] ||
                room->tiles[row][room->width_tiles - 1 - offset] !=
                    room->tiles[row][room->width_tiles - 1])
                return false;
    return true;
}

static int check_structure(const ArenaOptions *options)
{
    TEST_ASSERT_TRUE(arena_init_with_options(&arena, options));
    TEST_ASSERT_TRUE(arena_init_with_options(&other_arena, options));
    TEST_ASSERT_TRUE(memcmp(&arena, &other_arena, sizeof(arena)) == 0);
    for (i32 i = 0; i < ROOM_COUNT; i++)
    {
        const Room *room = &arena.rooms[i];
        TEST_ASSERT_EQ_INT(options->theme, room->theme);
        TEST_ASSERT_TRUE(room->width_tiles >= WINDOW_WIDTH / (2 * TILE_SIZE));
        TEST_ASSERT_TRUE(room->width_tiles <= ROOM_MAX_WIDTH_TILES);
        TEST_ASSERT_TRUE(room_validate_spawns(room));
        TEST_ASSERT_TRUE(spawns_are_fair(room));
        TEST_ASSERT_TRUE(rooms_mirror_each_other(room, &arena.rooms[ROOM_COUNT - 1 - i]));
    }
    return 0;
}

static int test_every_arena_is_deterministic_fair_and_mirrored(void)
{
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
        for (i32 difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty++)
            for (u32 seed = 0; seed < SEED_COUNT; seed++)
            {
                ArenaOptions options = procedural_options(theme, difficulty, seed);
                TEST_ASSERT_EQ_INT(0, check_structure(&options));
                for (i32 i = 0; i < ROOM_COUNT; i++)
                    TEST_ASSERT_TRUE(edges_are_clear(&arena.rooms[i]));
            }
    return 0;
}

static int test_first_attempts_are_playable(void)
{
    i32 valid = 0;
    i32 total = 0;
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
        for (i32 difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty++)
            for (u32 seed = (u32)(theme + difficulty) % SIMULATED_SEED_STEP; seed < SEED_COUNT;
                 seed += SIMULATED_SEED_STEP)
            {
                ArenaOptions options = procedural_options(theme, difficulty, seed);
                TEST_ASSERT_TRUE(arena_init_with_options(&arena, &options));
                for (i32 i = 0; i < ROOM_COUNT; i++, total++)
                    valid += combat_room_playable(&arena.rooms[i]);
            }
    printf("rooms playable at first attempt: %d / %d\n", valid, total);
    TEST_ASSERT_TRUE(valid * 100 >= total * 99);
    return 0;
}

static bool rooms_are_procedural(const Game *game)
{
    ArenaOptions handmade = arena_options_default();
    handmade.theme = game->arena_options.theme;
    arena_init_with_options(&other_arena, &handmade);
    for (i32 i = 0; i < ROOM_COUNT; i++)
        if (memcmp(&game->arena.rooms[i], &other_arena.rooms[i], sizeof(Room)) == 0)
            return false;
    return true;
}

static int test_game_never_falls_back_to_handmade_rooms(void)
{
    static Game game;
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
        for (i32 difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty++)
        {
            ArenaOptions options = procedural_options(theme, difficulty, 1000u + difficulty);
            game_set_arena_options(&game, &options);
            TEST_ASSERT_TRUE(game_regenerate_arena(&game));
            TEST_ASSERT_TRUE(rooms_are_procedural(&game));
        }
    return 0;
}

static int test_handmade_and_corridor_arenas_are_playable(void)
{
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
    {
        ArenaOptions options = arena_options_default();
        options.theme = (ArenaTheme)theme;
        TEST_ASSERT_EQ_INT(0, check_structure(&options));
        TEST_ASSERT_TRUE(arena_is_valid(&arena));
        TEST_ASSERT_TRUE(
            memcmp(arena.rooms[0].tiles, arena.rooms[1].tiles, sizeof(arena.rooms[0].tiles)) != 0);
        for (u32 seed = 0; seed < 5; seed++)
        {
            options = arena_options_corridor(seed);
            options.theme = (ArenaTheme)theme;
            TEST_ASSERT_EQ_INT(0, check_structure(&options));
            TEST_ASSERT_TRUE(arena_is_valid(&arena));
        }
    }
    return 0;
}

static void append_shape(Room *room, const PieceShape *shape, i32 *width)
{
    room_stamp_shape(room, shape, *width, 0);
    *width += shape->width;
}

static void append_approach(Room *room, i32 level, i32 *width)
{
    static const char *const ROWS[PIECE_MAX_ROWS] = {"##########"};
    PieceShape approach;
    piece_shape_from_rows(&approach, ROWS, NULL, 0);
    room_stamp_shape(room, &approach, *width, level);
    *width += approach.width;
}

static void build_piece_room(Room *room, i32 theme, PieceRole role, PieceShape shape)
{
    i32 width = 0;
    room_clear(room, (ArenaTheme)theme);
    append_approach(room, shape.entry_level, &width);
    append_shape(room, &shape, &width);
    if (role == PIECE_DUEL_HALF)
    {
        piece_shape_flip(&shape);
        append_shape(room, &shape, &width);
    }
    append_approach(room, shape.exit_level, &width);
    room_finish(room, width, SPAWN_CENTER);
}

static int check_piece(const TerrainPiece *piece, i32 theme, i32 stretch)
{
    static Room room;
    PieceShape shape;
    TEST_ASSERT_TRUE(piece_shape_from_rows(&shape, piece->rows, piece->stretch_columns, stretch));
    TEST_ASSERT_TRUE(piece_shape_fits_jump(&shape, jump_limits_from_player()));
    build_piece_room(&room, theme, piece->role, shape);
    if (!combat_room_playable(&room))
    {
        fprintf(stderr, "Unplayable piece: %s (stretch %d)\n", piece->name, stretch);
        return 1;
    }
    return 0;
}

static int test_every_terrain_piece_is_playable_alone(void)
{
    for (i32 index = 0; index < terrain_piece_count(); index++)
        for (i32 theme = 0; theme < THEME_COUNT; theme++)
        {
            const TerrainPiece *piece = terrain_piece_at(index);
            if (!(piece->themes & (1u << theme)))
                continue;
            for (i32 stretch = 0; stretch <= piece->max_stretch; stretch++)
                TEST_ASSERT_EQ_INT(0, check_piece(piece, theme, stretch));
        }
    return 0;
}

static u64 hash_tiles(const Room *room)
{
    u64 hash = 1469598103934665603u;
    for (i32 row = 0; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < ROOM_MAX_WIDTH_TILES; column++)
            hash = (hash ^ (u64)room->tiles[row][column]) * 1099511628211u;
    return hash;
}

static i32 count_distinct_rooms(i32 theme, i32 difficulty, i32 room_index)
{
    u64 hashes[SEED_COUNT];
    i32 distinct = 0;
    for (u32 seed = 0; seed < SEED_COUNT; seed++)
    {
        ArenaOptions options = procedural_options(theme, difficulty, seed);
        arena_init_with_options(&arena, &options);
        u64 hash = hash_tiles(&arena.rooms[room_index]);
        i32 known = 0;
        while (known < distinct && hashes[known] != hash)
            known++;
        if (known == distinct)
            hashes[distinct++] = hash;
    }
    return distinct;
}

static int test_seeds_produce_distinct_rooms(void)
{
    i32 fewest = SEED_COUNT;
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
        for (i32 difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty += 5)
            for (i32 room = 0; room <= MIDDLE_ROOM; room++)
            {
                i32 distinct = count_distinct_rooms(theme, difficulty, room);
                fewest = distinct < fewest ? distinct : fewest;
            }
    printf("fewest distinct rooms for %d seeds: %d\n", SEED_COUNT, fewest);
    TEST_ASSERT_TRUE(fewest * 100 >= SEED_COUNT * MIN_DISTINCT_PERCENT);
    return 0;
}

static i32 ground_row(const Room *room, i32 column)
{
    i32 row = GROUND_BASE_ROW;
    if (room_get_tile(room, column, row) != TILE_SOLID)
        return ROOM_HEIGHT_TILES;
    while (room_get_tile(room, column, row - 1) == TILE_SOLID)
        row--;
    return row;
}

static bool is_floating(TileType tile)
{
    return tile == TILE_PLATFORM || tile == TILE_CLOUD;
}

static i32 count_terrain_features(const Room *room)
{
    i32 features = 0;
    for (i32 column = 1; column < room->width_tiles; column++)
    {
        features += ground_row(room, column) != ground_row(room, column - 1);
        features += room->tiles[0][column] && !room->tiles[0][column - 1];
        for (i32 row = 0; row < GROUND_BASE_ROW; row++)
            features +=
                is_floating(room->tiles[row][column]) && !is_floating(room->tiles[row][column - 1]);
    }
    return features;
}

static void count_features_by_distance(i32 difficulty, i32 totals[MIDDLE_ROOM + 1])
{
    memset(totals, 0, sizeof(i32) * (MIDDLE_ROOM + 1));
    for (i32 theme = 0; theme < THEME_COUNT; theme++)
        for (u32 seed = 0; seed < SEED_COUNT; seed++)
        {
            ArenaOptions options = procedural_options(theme, difficulty, seed);
            arena_init_with_options(&arena, &options);
            for (i32 distance = 0; distance <= MIDDLE_ROOM; distance++)
                totals[distance] += count_terrain_features(&arena.rooms[MIDDLE_ROOM - distance]);
        }
}

static int test_terrain_gets_busier_with_difficulty_and_distance(void)
{
    i32 previous_total = 0;
    for (i32 difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty++)
    {
        i32 totals[MIDDLE_ROOM + 1];
        count_features_by_distance(difficulty, totals);
        i32 total = totals[0] + totals[1] + totals[2];
        printf("difficulty %2d: average features center %.1f middle %.1f end %.1f\n", difficulty,
               totals[0] / (f32)(THEME_COUNT * SEED_COUNT),
               totals[1] / (f32)(THEME_COUNT * SEED_COUNT),
               totals[2] / (f32)(THEME_COUNT * SEED_COUNT));
        TEST_ASSERT_TRUE(totals[0] < totals[1] && totals[1] < totals[2]);
        TEST_ASSERT_TRUE(total > previous_total);
        previous_total = total;
    }
    return 0;
}

static int test_new_attempt_changes_the_room(void)
{
    ArenaOptions options = procedural_options(ARENA_THEME_MINES, 5, 42);
    TEST_ASSERT_TRUE(arena_init_with_options(&arena, &options));
    for (i32 distance = 0; distance <= MIDDLE_ROOM; distance++)
    {
        u64 before = hash_tiles(&arena.rooms[MIDDLE_ROOM - distance]);
        arena_build_room_pair(&arena, &options, distance, 1);
        TEST_ASSERT_TRUE(before != hash_tiles(&arena.rooms[MIDDLE_ROOM - distance]));
    }
    return 0;
}

int main(void)
{
    static const TestCase CASES[] = {
        {"every_arena_is_deterministic_fair_and_mirrored",
         test_every_arena_is_deterministic_fair_and_mirrored},
        {"every_terrain_piece_is_playable_alone", test_every_terrain_piece_is_playable_alone},
        {"first_attempts_are_playable", test_first_attempts_are_playable},
        {"game_never_falls_back_to_handmade_rooms", test_game_never_falls_back_to_handmade_rooms},
        {"handmade_and_corridor_arenas_are_playable",
         test_handmade_and_corridor_arenas_are_playable},
        {"seeds_produce_distinct_rooms", test_seeds_produce_distinct_rooms},
        {"terrain_gets_busier_with_difficulty_and_distance",
         test_terrain_gets_busier_with_difficulty_and_distance},
        {"new_attempt_changes_the_room", test_new_attempt_changes_the_room},
    };
    i32 failures = 0;
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++)
    {
        bool passed = CASES[i].func() == 0;
        printf("[%s] generation::%s\n", passed ? "PASS" : "FAIL", CASES[i].name);
        failures += !passed;
    }
    return failures == 0 ? 0 : 1;
}
