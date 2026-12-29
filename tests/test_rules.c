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

static void thrust_into_matching_guard(void)
{
    PlayerCommand thrust = {.thrust_pressed = true};
    prepare_duel(200, 270);
    step(&thrust, &idle);
    for (i32 i = 0; i < 10 && !fighter(1)->is_parrying; i++)
        step_idle(1);
}

static int test_parry_pushes_attacker_back(void)
{
    thrust_into_matching_guard();
    TEST_ASSERT_TRUE(fighter(1)->is_parrying);
    f32 parried_at = fighter(0)->pos.x;
    step_idle(12);
    TEST_ASSERT_TRUE(fighter(0)->pos.x < parried_at - 8);
    return 0;
}

static int test_parry_opens_attacker_to_a_riposte(void)
{
    PlayerCommand thrust = {.thrust_pressed = true};
    thrust_into_matching_guard();
    step(&thrust, &thrust);
    step_idle(8);
    TEST_ASSERT_TRUE(!fighter(0)->alive);
    TEST_ASSERT_TRUE(fighter(1)->alive);
    return 0;
}

static int test_parried_attacker_recovers_guard(void)
{
    thrust_into_matching_guard();
    step_idle(30);
    TEST_ASSERT_TRUE(blade_is_lethal(&combat.fighters[0]));
    return 0;
}

static int test_standing_bodies_do_not_cross(void)
{
    PlayerCommand run_right = {.right_pressed = true};
    prepare_duel(200, 300);
    fighter(0)->has_sword = fighter(1)->has_sword = false;
    for (i32 i = 0; i < 60; i++)
        step(&run_right, &idle);
    TEST_ASSERT_EQ_INT(300, (int)fighter(1)->pos.x);
    TEST_ASSERT_TRUE(fighter(0)->pos.x + PLAYER_WIDTH <= fighter(1)->pos.x + 0.5f);
    return 0;
}

static int test_roll_passes_through_a_standing_body(void)
{
    PlayerCommand run_right = {.right_pressed = true};
    PlayerCommand roll_right = {.right_pressed = true, .crouch_held = true, .roll_pressed = true};
    prepare_duel(200, 260);
    fighter(0)->has_sword = fighter(1)->has_sword = false;
    for (i32 i = 0; i < 40; i++)
        step(&roll_right, &idle);
    for (i32 i = 0; i < 20; i++)
        step(&run_right, &idle);
    TEST_ASSERT_TRUE(fighter(0)->pos.x > fighter(1)->pos.x + PLAYER_WIDTH);
    return 0;
}

static int test_sword_dropped_at_a_ledge_stays_on_it(void)
{
    prepare_duel(200, 900);
    Room *room = arena_get_current_room(&arena);
    room->tiles[FLOOR_ROW][PIT_COLUMN] = TILE_EMPTY;
    combat_drop_sword(&combat, (Vec2){(PIT_COLUMN + 1) * TILE_SIZE - 10.0f, FLOOR_Y - 40});
    step_idle(240);
    TEST_ASSERT_TRUE(combat.ground_swords[0].active);
    TEST_ASSERT_EQ_INT((int)FLOOR_Y, (int)combat.ground_swords[0].pos.y);
    return 0;
}

static int test_sword_falling_into_a_pit_is_lost(void)
{
    prepare_duel(200, 900);
    Room *room = arena_get_current_room(&arena);
    room->tiles[FLOOR_ROW][PIT_COLUMN] = TILE_EMPTY;
    combat_drop_sword(&combat, (Vec2){PIT_COLUMN * TILE_SIZE + 4.0f, FLOOR_Y - 40});
    step_idle(240);
    TEST_ASSERT_TRUE(!combat.ground_swords[0].active);
    return 0;
}

static int test_new_sword_replaces_the_farthest_one(void)
{
    prepare_duel(200, 900);
    combat_drop_sword(&combat, (Vec2){500, FLOOR_Y});
    combat_drop_sword(&combat, (Vec2){1000, FLOOR_Y});
    combat_drop_sword(&combat, (Vec2){520, FLOOR_Y});
    TEST_ASSERT_EQ_INT(500, (int)combat.ground_swords[0].pos.x);
    TEST_ASSERT_EQ_INT(520, (int)combat.ground_swords[1].pos.x);
    return 0;
}

static int test_sword_thrown_against_a_wall_stays_reachable(void)
{
    PlayerCommand throw_sword = {.throw_pressed = true};
    f32 wall_x = PIT_COLUMN * TILE_SIZE;
    prepare_duel(wall_x - PLAYER_WIDTH, 900);
    Room *room = arena_get_current_room(&arena);
    for (i32 row = 0; row < FLOOR_ROW; row++)
        room->tiles[row][PIT_COLUMN] = TILE_SOLID;
    step(&throw_sword, &idle);
    step_idle(60);
    TEST_ASSERT_TRUE(combat.ground_swords[0].active);
    TEST_ASSERT_TRUE(combat.ground_swords[0].pos.x + PLAYER_WIDTH <= wall_x);
    TEST_ASSERT_EQ_INT((int)FLOOR_Y, (int)combat.ground_swords[0].pos.y);
    return 0;
}

static int test_throw_does_not_interrupt_a_roll(void)
{
    PlayerCommand roll = {.roll_pressed = true, .right_pressed = true};
    PlayerCommand throw_sword = {.throw_pressed = true};
    prepare_duel(200, 900);
    step(&roll, &idle);
    step(&throw_sword, &idle);
    TEST_ASSERT_EQ_INT(FIGHTER_ACTION_ROLL, fighter(0)->action);
    TEST_ASSERT_TRUE(fighter(0)->has_sword);
    return 0;
}

static void press_up_and_attack(i32 ticks_holding_up)
{
    PlayerInput input = {0};
    PlayerCommand command;
    input.actions[ACTION_UP] = (InputState){.down = true, .pressed = true};
    for (i32 i = 0; i < ticks_holding_up; i++)
    {
        game_build_player_command_from_input(&command, &input);
        step(&command, &idle);
        input.actions[ACTION_UP].pressed = false;
    }
    input.actions[ACTION_THRUST] = (InputState){.down = true, .pressed = true};
    game_build_player_command_from_input(&command, &input);
    step(&command, &idle);
}

static int test_attack_right_after_raising_guard_is_a_high_thrust(void)
{
    prepare_duel(200, 900);
    press_up_and_attack(2);
    TEST_ASSERT_TRUE(fighter(0)->has_sword);
    TEST_ASSERT_EQ_INT(FIGHTER_ACTION_ATTACK_HIGH, fighter(0)->action);
    return 0;
}

static int test_attack_while_holding_guard_up_throws(void)
{
    prepare_duel(200, 900);
    press_up_and_attack(20);
    TEST_ASSERT_TRUE(!fighter(0)->has_sword);
    TEST_ASSERT_TRUE(combat.thrown_sword.active);
    return 0;
}

static int test_unarmed_attack_works_while_holding_up(void)
{
    prepare_duel(200, 900);
    fighter(0)->has_sword = false;
    press_up_and_attack(20);
    TEST_ASSERT_TRUE(fighter(0)->is_attacking);
    return 0;
}

static int test_buffered_thrust_does_not_start_in_the_air(void)
{
    PlayerCommand jump = {.jump_pressed = true, .thrust_pressed = true};
    prepare_duel(200, 900);
    fighter(0)->attack_cooldown = FIXED_DT * 3;
    step(&jump, &idle);
    for (i32 i = 0; i < 4; i++)
    {
        step_idle(1);
        TEST_ASSERT_TRUE(!fighter(0)->is_attacking);
    }
    return 0;
}

static void respawn_defender(f32 runner_x)
{
    prepare_duel(runner_x, 900);
    combat.runner_index = 0;
    fighter(1)->alive = false;
    combat.respawn_timers[1] = DEFAULT_RESPAWN_DELAY;
    step_idle(1);
}

static int test_defender_respawns_ahead_of_runner(void)
{
    respawn_defender(300);
    TEST_ASSERT_TRUE(fighter(1)->alive);
    TEST_ASSERT_TRUE(fighter(1)->pos.x > 300 + 150);
    return 0;
}

static int test_defender_never_respawns_on_a_runner_near_the_exit(void)
{
    f32 runner_x = TEST_ROOM_WIDTH * TILE_SIZE - 60.0f;
    respawn_defender(runner_x);
    TEST_ASSERT_TRUE(fighter(1)->alive);
    TEST_ASSERT_TRUE(fabsf(fighter(1)->pos.x - runner_x) > 100);
    TEST_ASSERT_TRUE(!fighter(1)->facing_right == (fighter(1)->pos.x > runner_x));
    return 0;
}

static int test_respawn_avoids_an_opponent_on_the_spawn(void)
{
    prepare_duel(200, 900);
    Vec2 spawn = arena_get_current_room(&arena)->spawns.defender_spawn;
    fighter(0)->pos.x = spawn.x;
    fighter(1)->alive = false;
    combat.respawn_timers[1] = DEFAULT_RESPAWN_DELAY;
    step_idle(1);
    TEST_ASSERT_TRUE(fighter(1)->alive);
    TEST_ASSERT_TRUE(fabsf(fighter(1)->pos.x - spawn.x) > 100);
    return 0;
}

static int test_double_death_restarts_quickly(void)
{
    prepare_duel(300, 900);
    fighter(0)->alive = fighter(1)->alive = false;
    i32 wait = (i32)(DOUBLE_DEATH_RESPAWN_DELAY / FIXED_DT);
    step_idle(wait - 2);
    TEST_ASSERT_TRUE(!fighter(0)->alive && !fighter(1)->alive);
    step_idle(4);
    TEST_ASSERT_TRUE(fighter(0)->alive && fighter(1)->alive);
    return 0;
}

static int test_disarm_is_credited_to_its_author(void)
{
    static Game game;
    FrameInput input = {0};
    TEST_ASSERT_TRUE(game_init(&game));
    game_start_match(&game);
    game.combat.fighters[1].controller.type = CONTROLLER_HUMAN;
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        game.combat.fighters[i].state.pos = (Vec2){200.0f + i * 40, FLOOR_Y};
    game.combat.fighters[0].state.sword_line = SWORD_LINE_HIGH;
    input.players[0].actions[ACTION_DOWN].pressed = true;
    game_update(&game, &input, FIXED_DT);
    game_shutdown(&game);
    TEST_ASSERT_TRUE(!game.combat.fighters[1].state.has_sword);
    TEST_ASSERT_EQ_INT(1, game.match_stats.disarms[0]);
    TEST_ASSERT_EQ_INT(0, game.match_stats.disarms[1]);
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

static int test_dive_kick_never_thrusts_the_sword(void)
{
    prepare_duel(200, 700);
    fighter(0)->action = FIGHTER_ACTION_DIVE_KICK;
    fighter(0)->action_duration = 0.4f;
    fighter(0)->action_time = 0.2f;
    fighter(0)->is_attacking = true;
    TEST_ASSERT_TRUE(combat_sword_reach(&combat.fighters[0]) == 0);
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
        {"parry_pushes_attacker_back", test_parry_pushes_attacker_back},
        {"parry_opens_attacker_to_a_riposte", test_parry_opens_attacker_to_a_riposte},
        {"parried_attacker_recovers_guard", test_parried_attacker_recovers_guard},
        {"standing_bodies_do_not_cross", test_standing_bodies_do_not_cross},
        {"roll_passes_through_a_standing_body", test_roll_passes_through_a_standing_body},
        {"sword_dropped_at_a_ledge_stays_on_it", test_sword_dropped_at_a_ledge_stays_on_it},
        {"sword_falling_into_a_pit_is_lost", test_sword_falling_into_a_pit_is_lost},
        {"new_sword_replaces_the_farthest_one", test_new_sword_replaces_the_farthest_one},
        {"sword_thrown_against_a_wall_stays_reachable",
         test_sword_thrown_against_a_wall_stays_reachable},
        {"throw_does_not_interrupt_a_roll", test_throw_does_not_interrupt_a_roll},
        {"attack_right_after_raising_guard_is_a_high_thrust",
         test_attack_right_after_raising_guard_is_a_high_thrust},
        {"attack_while_holding_guard_up_throws", test_attack_while_holding_guard_up_throws},
        {"unarmed_attack_works_while_holding_up", test_unarmed_attack_works_while_holding_up},
        {"buffered_thrust_does_not_start_in_the_air",
         test_buffered_thrust_does_not_start_in_the_air},
        {"defender_respawns_ahead_of_runner", test_defender_respawns_ahead_of_runner},
        {"defender_never_respawns_on_a_runner_near_the_exit",
         test_defender_never_respawns_on_a_runner_near_the_exit},
        {"respawn_avoids_an_opponent_on_the_spawn", test_respawn_avoids_an_opponent_on_the_spawn},
        {"double_death_restarts_quickly", test_double_death_restarts_quickly},
        {"dive_kick_never_thrusts_the_sword", test_dive_kick_never_thrusts_the_sword},
        {"disarm_is_credited_to_its_author", test_disarm_is_credited_to_its_author},
    };
    return run_test_cases("rules", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
