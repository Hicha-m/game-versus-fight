#include "game/arena/arena.h"
#include "test_common.h"

static int test_arena_init_sets_defaults(void)
{
    Arena arena = {0};

    TEST_ASSERT_TRUE(arena_init(&arena));
    TEST_ASSERT_EQ_INT(ROOM_COUNT, arena.room_count);
    TEST_ASSERT_EQ_INT(2, arena.current_room);
    return 0;
}

static int test_arena_build_default_sets_center_room(void)
{
    Arena arena = {0};
    const Room *room;

    TEST_ASSERT_TRUE(arena_init(&arena));
    arena_build_default(&arena);

    room = arena_get_current_room_const(&arena);
    TEST_ASSERT_TRUE(room != NULL);
    TEST_ASSERT_EQ_INT(ROOM_TYPE_CENTER, room->type);
    TEST_ASSERT_TRUE(room->width_tiles >= WINDOW_WIDTH / (2 * TILE_SIZE));
    for (i32 column = 0; column < room->width_tiles; column++)
        TEST_ASSERT_EQ_INT(TILE_SOLID, room_get_tile(room, column, 20));
    return 0;
}

static int test_room_get_tile_out_of_bounds_is_empty(void)
{
    Arena arena = {0};
    const Room *room;

    TEST_ASSERT_TRUE(arena_init(&arena));
    arena_build_default(&arena);
    room = arena_get_current_room_const(&arena);
    TEST_ASSERT_TRUE(room != NULL);

    TEST_ASSERT_EQ_INT(TILE_EMPTY, room_get_tile(room, -1, 0));
    TEST_ASSERT_EQ_INT(TILE_EMPTY, room_get_tile(room, 0, -1));
    TEST_ASSERT_EQ_INT(TILE_EMPTY, room_get_tile(room, room->width_tiles, 1));
    TEST_ASSERT_EQ_INT(TILE_EMPTY, room_get_tile(room, 1, room->height_tiles));
    return 0;
}

static int test_arena_transition_right_and_left(void)
{
    Arena arena = {0};
    Vec2 pos = {0};
    const Room *room;

    TEST_ASSERT_TRUE(arena_init(&arena));
    arena_build_default(&arena);
    room = arena_get_current_room_const(&arena);
    TEST_ASSERT_TRUE(room != NULL);

    pos.x = room->transition.right_trigger_x - PLAYER_WIDTH;
    pos.y = 0.0f;
    TEST_ASSERT_TRUE(arena_can_transition_right(&arena, &pos));
    TEST_ASSERT_TRUE(arena_transition_right(&arena));
    TEST_ASSERT_EQ_INT(3, arena.current_room);

    room = arena_get_current_room_const(&arena);
    TEST_ASSERT_TRUE(room != NULL);
    pos.x = room->transition.left_trigger_x;
    TEST_ASSERT_TRUE(arena_can_transition_left(&arena, &pos));
    TEST_ASSERT_TRUE(arena_transition_left(&arena));
    TEST_ASSERT_EQ_INT(2, arena.current_room);
    return 0;
}

static int test_arena_init_with_options_sets_room_metadata(void)
{
    Arena arena = {0};
    ArenaOptions options = arena_options_procedural(12345u, 5);

    TEST_ASSERT_TRUE(arena_init_with_options(&arena, &options));
    TEST_ASSERT_EQ_INT(ROOM_COUNT, arena.room_count);
    TEST_ASSERT_EQ_INT(ROOM_COUNT / 2, arena.current_room);
    for (i32 i = 0; i < ROOM_COUNT; ++i)
    {
        const Room *room = arena_get_room_const(&arena, i);
        TEST_ASSERT_TRUE(room != NULL);
        TEST_ASSERT_EQ_INT(i, room->type);
        TEST_ASSERT_EQ_INT(ROOM_HEIGHT_TILES, room->height_tiles);
        TEST_ASSERT_TRUE(room->transition.right_trigger_x > room->transition.left_trigger_x);
    }
    return 0;
}

static int test_arena_rejects_invalid_options(void)
{
    Arena arena = {0};
    ArenaOptions options = arena_options_default();

    TEST_ASSERT_TRUE(!arena_init_with_options(NULL, &options));
    TEST_ASSERT_TRUE(!arena_init_with_options(&arena, NULL));
    options.theme = (ArenaTheme)4;
    TEST_ASSERT_TRUE(!arena_init_with_options(&arena, &options));
    options = arena_options_default();
    options.mode = (ArenaGenerationMode)3;
    TEST_ASSERT_TRUE(!arena_init_with_options(&arena, &options));
    TEST_ASSERT_EQ_INT(10, arena_options_procedural(1u, 99).difficulty);
    TEST_ASSERT_EQ_INT(0, arena_options_procedural(1u, -4).difficulty);
    return 0;
}

int run_arena_tests(void)
{
    TestCase cases[] = {
        {"init_sets_defaults", test_arena_init_sets_defaults},
        {"build_default_sets_center_room", test_arena_build_default_sets_center_room},
        {"room_get_tile_out_of_bounds_is_empty", test_room_get_tile_out_of_bounds_is_empty},
        {"transition_right_and_left", test_arena_transition_right_and_left},
        {"init_with_options_sets_room_metadata", test_arena_init_with_options_sets_room_metadata},
        {"rejects_invalid_options", test_arena_rejects_invalid_options},
    };

    return run_test_cases("arena", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
