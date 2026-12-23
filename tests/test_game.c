#include "game/game.h"
#include "test_common.h"
#include "game/game_internal.h"

static int test_game_init_initializes_match_state(void)
{
    Game game = {0};

    TEST_ASSERT_TRUE(game_init(&game));
    TEST_ASSERT_EQ_INT(GAME_PHASE_MENU, game.phase);
    TEST_ASSERT_EQ_INT(CONTROLLER_HUMAN, game.combat.fighters[0].controller.type);
    TEST_ASSERT_EQ_INT(CONTROLLER_AI, game.combat.fighters[1].controller.type);
    TEST_ASSERT_TRUE(!game.combat.fighters[0].state.alive);
    TEST_ASSERT_TRUE(!game.combat.fighters[1].state.alive);
    game_shutdown(&game);
    return 0;
}

static int test_game_update_pause_toggles_phase(void)
{
    Game game = {0};
    FrameInput input = {0};

    TEST_ASSERT_TRUE(game_init(&game));

    game_start_match(&game);
    input.pause.pressed = true;
    game_update(&game, &input, FIXED_DT);
    TEST_ASSERT_EQ_INT(GAME_PHASE_PAUSED, game.phase);

    input.pause.pressed = false;
    input.players[0].actions[ACTION_THRUST].pressed = true;
    game_update(&game, &input, FIXED_DT);
    TEST_ASSERT_EQ_INT(GAME_PHASE_MATCH, game.phase);

    game_shutdown(&game);
    return 0;
}

static int test_game_update_ignores_null_input(void)
{
    Game game = {0};
    Game snapshot = {0};
    TEST_ASSERT_TRUE(game_init(&game));

    game.phase = GAME_PHASE_PAUSED;
    game.arena.current_room = 2;
    game.combat.fighters[0].state.pos.x = 123.0f;
    game.combat.fighters[0].state.pos.y = 45.0f;
    game.combat.fighters[0].state.alive = false;
    game.combat.fighters[1].state.attack_cooldown = 0.75f;
    game.match_stats.rounds_played = 7;
    game.match_stats.wins[0] = 3;
    game.match_stats.kills[1] = 2;

    snapshot = game;

    game_update(&game, NULL, FIXED_DT);

    TEST_ASSERT_EQ_INT(snapshot.phase, game.phase);
    TEST_ASSERT_EQ_INT(snapshot.arena.current_room, game.arena.current_room);
    TEST_ASSERT_EQ_INT(snapshot.combat.fighters[0].state.alive,
                       game.combat.fighters[0].state.alive);
    TEST_ASSERT_TRUE(memcmp(&snapshot.combat.fighters[0].state.pos,
                            &game.combat.fighters[0].state.pos,
                            sizeof(snapshot.combat.fighters[0].state.pos)) == 0);
    TEST_ASSERT_TRUE(snapshot.combat.fighters[1].state.attack_cooldown ==
                     game.combat.fighters[1].state.attack_cooldown);
    TEST_ASSERT_EQ_INT(snapshot.match_stats.rounds_played, game.match_stats.rounds_played);
    TEST_ASSERT_EQ_INT(snapshot.match_stats.wins[0], game.match_stats.wins[0]);
    TEST_ASSERT_EQ_INT(snapshot.match_stats.kills[1], game.match_stats.kills[1]);
    game_shutdown(&game);
    return 0;
}

static MenuState state_after_back(MenuState state, ArenaGenerationMode mode)
{
    MenuContext menu = {0};
    FrameInput input = {0};
    menu_init(&menu);
    menu.arena_options.mode = mode;
    menu_set_state(&menu, state);
    menu.selected_option = mode == ARENA_MODE_DEFAULT ? 0 : 3 + (i32)mode;
    input.players[0].actions[ACTION_THROW].pressed = true;
    menu_update(&menu, &input, FIXED_DT);
    return menu_get_state(&menu);
}

static int test_menu_back_returns_to_previous_screen(void)
{
    TEST_ASSERT_EQ_INT(MENU_STATE_PLAY_MODE,
                       state_after_back(MENU_STATE_ARENA_MODE, ARENA_MODE_DEFAULT));
    TEST_ASSERT_EQ_INT(MENU_STATE_ARENA_DIFFICULTY,
                       state_after_back(MENU_STATE_ARENA_SEED, ARENA_MODE_PROCEDURAL));
    TEST_ASSERT_EQ_INT(MENU_STATE_ARENA_MODE,
                       state_after_back(MENU_STATE_ARENA_SEED, ARENA_MODE_CORRIDOR));
    return 0;
}

static int test_seed_chooses_the_generated_theme(void)
{
    FrameInput input = {0};
    input.players[0].actions[ACTION_THRUST].pressed = true;
    for (u32 theme = ARENA_THEME_CASTLE; theme <= ARENA_THEME_CLOUDS; theme++)
    {
        MenuContext menu = {0};
        menu_init(&menu);
        menu.arena_options.mode = ARENA_MODE_PROCEDURAL;
        menu_set_state(&menu, MENU_STATE_ARENA_SEED);
        menu.arena_options.seed = 400 + theme;
        menu_update(&menu, &input, FIXED_DT);
        TEST_ASSERT_EQ_INT(MENU_ACTION_START_MATCH, menu_get_action(&menu));
        TEST_ASSERT_EQ_INT(theme, menu.arena_options.theme);
    }
    return 0;
}

static int test_saved_difficulty_is_preselected(void)
{
    MenuContext menu = {0};
    menu_init(&menu);
    menu.config.ai_difficulty = AI_DIFFICULTY_HARD;
    menu_set_state(&menu, MENU_STATE_DIFFICULTY);
    TEST_ASSERT_EQ_INT(AI_DIFFICULTY_HARD, menu_get_selected_option(&menu));
    return 0;
}

int run_game_tests(void)
{
    TestCase cases[] = {
        {"init_initializes_match_state", test_game_init_initializes_match_state},
        {"update_pause_toggles_phase", test_game_update_pause_toggles_phase},
        {"update_ignores_null_input", test_game_update_ignores_null_input},
        {"seed_chooses_the_generated_theme", test_seed_chooses_the_generated_theme},
        {"saved_difficulty_is_preselected", test_saved_difficulty_is_preselected},
        {"menu_back_returns_to_previous_screen", test_menu_back_returns_to_previous_screen},
    };

    return run_test_cases("game", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
