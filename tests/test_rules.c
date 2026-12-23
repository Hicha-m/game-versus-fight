#include <math.h>

#include "game/combat/combat_internal.h"
#include "game/game_internal.h"
#include "test_common.h"

#define FLOOR_Y 592.0f
#define FLOOR_ROW 20
#define PIT_COLUMN 10
#define TEST_ROOM_WIDTH 40

static Arena arena;
static CombatState combat;
static const PlayerCommand idle = {0};

static void prepare_flat_room(void)
{
    arena_init(&arena);
    arena_build_default(&arena);
    Room *room = arena_get_current_room(&arena);
    memset(room->tiles, 0, sizeof(room->tiles));
    room->width_tiles = TEST_ROOM_WIDTH;
    for (i32 column = 0; column < TEST_ROOM_WIDTH; column++)
        room->tiles[FLOOR_ROW][column] = TILE_SOLID;
}

static void prepare_duel(f32 left_x, f32 right_x)
{
    prepare_flat_room();
    combat_init(&combat);
    combat_reset_round(&combat, &arena);
    combat.fighters[0].state.pos = (Vec2){left_x, FLOOR_Y};
    combat.fighters[1].state.pos = (Vec2){right_x, FLOOR_Y};
}

static void step(const PlayerCommand *first, const PlayerCommand *second)
{
    combat_step(&combat, &arena, first, second, FIXED_DT);
}

static void step_idle(i32 ticks)
{
    for (i32 i = 0; i < ticks; i++)
        step(&idle, &idle);
}

static FighterState *fighter(i32 index)
{
    return &combat.fighters[index].state;
}

static int test_body_killed_in_the_air_falls_to_the_floor(void)
{
    prepare_duel(200, 700);
    fighter(1)->pos.y = 300;
    fighter(1)->grounded = false;
    combat_record_kill(&combat, 0, 1, true);
    step_idle(90);
    TEST_ASSERT_TRUE(!fighter(1)->alive);
    TEST_ASSERT_EQ_INT((int)FLOOR_Y, (int)fighter(1)->pos.y);
    TEST_ASSERT_EQ_INT(FIGHTER_ACTION_DEAD, fighter(1)->action);
    return 0;
}

static int test_mutual_impalement_kills_both(void)
{
    prepare_duel(200, 240);
    fighter(0)->sword_line = SWORD_LINE_HIGH;
    fighter(1)->sword_line = SWORD_LINE_MID;
    fighter(0)->vel.x = 100;
    fighter(1)->vel.x = -100;
    combat_resolve_attacks(&combat);
    TEST_ASSERT_TRUE(!fighter(0)->alive);
    TEST_ASSERT_TRUE(!fighter(1)->alive);
    TEST_ASSERT_TRUE(!combat.kill_counts_for_progress);
    return 0;
}

static int test_simultaneous_punches_stun_both(void)
{
    prepare_duel(200, 230);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        fighter(i)->has_sword = false;
        fighter(i)->is_attacking = true;
    }
    combat_resolve_attacks(&combat);
    TEST_ASSERT_TRUE(fighter(0)->is_stunned);
    TEST_ASSERT_TRUE(fighter(1)->is_stunned);
    return 0;
}

static int test_corpse_does_not_follow_the_runner_to_the_next_room(void)
{
    static Game game;
    TEST_ASSERT_TRUE(game_init(&game));
    game_start_match(&game);
    game.room_push_direction = 1;
    const Room *room = arena_get_current_room_const(&game.arena);
    game.combat.fighters[0].state.pos.x = room->transition.right_trigger_x;
    game_handle_room_transitions(&game);
    game_shutdown(&game);
    TEST_ASSERT_EQ_INT(3, game.arena.current_room);
    TEST_ASSERT_TRUE(game.combat.fighters[1].state.pos.y >= ROOM_HEIGHT_TILES * TILE_SIZE);
    return 0;
}

int run_rules_tests(void)
{
    TestCase cases[] = {
        {"body_killed_in_the_air_falls_to_the_floor",
         test_body_killed_in_the_air_falls_to_the_floor},
        {"corpse_does_not_follow_the_runner_to_the_next_room",
         test_corpse_does_not_follow_the_runner_to_the_next_room},
        {"mutual_impalement_kills_both", test_mutual_impalement_kills_both},
        {"simultaneous_punches_stun_both", test_simultaneous_punches_stun_both},
    };
    return run_test_cases("rules", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
