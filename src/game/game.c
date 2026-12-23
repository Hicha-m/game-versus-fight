#include <string.h>

#include "game/game.h"
#include "game_internal.h"
#include "utils/log.h"

#define VICTORY_SCENE_DURATION 4.0f

bool game_init(Game *game)
{
    if (!game)
        return false;
    memset(game, 0, sizeof(*game));
    game->phase = GAME_PHASE_MENU;
    game->arena_options = arena_options_default();

    if (!menu_init(&game->menu) || !arena_init_with_options(&game->arena, &game->arena_options) ||
        !combat_init(&game->combat))
        return false;
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        if (!ai_init(&game->ai_controllers[i]))
            return false;
        ai_set_algorithm(&game->ai_controllers[i], AI_ALGO_SCRIPTED);
    }
    ai_set_difficulty(&game->ai_controllers[0], AI_DIFFICULTY_EASY);
    ai_set_difficulty(&game->ai_controllers[1], AI_DIFFICULTY_EXPERT);
    game->combat.fighters[0].controller.type = CONTROLLER_HUMAN;
    game->combat.fighters[1].controller.type = CONTROLLER_AI;
    return true;
}

void game_shutdown(Game *game)
{
    if (!game)
        return;
    menu_shutdown(&game->menu);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        ai_shutdown(&game->ai_controllers[i]);
    arena_shutdown(&game->arena);
}

void game_set_arena_options(Game *game, const ArenaOptions *options)
{
    if (game && options)
        game->arena_options = *options;
}

bool game_is_quit_requested(const Game *game)
{
    return game && game->quit_requested;
}

static void start_match_from_menu(Game *game)
{
    game_set_arena_options(game, &game->menu.arena_options);
    if (!game_regenerate_arena(game))
    {
        log_error("Arena validation failed");
        return;
    }
    game->combat.fighters[0].controller.type = CONTROLLER_HUMAN;
    game->combat.fighters[1].controller.type =
        game->menu.is_solo ? CONTROLLER_AI : CONTROLLER_HUMAN;
    if (game->menu.is_solo)
        ai_set_difficulty(&game->ai_controllers[1], game->menu.selected_difficulty);
    game_start_match(game);
}

static void return_to_main_menu(Game *game)
{
    game->phase = GAME_PHASE_MENU;
    menu_set_state(&game->menu, MENU_STATE_MAIN);
}

static void update_menu(Game *game, const FrameInput *input, f32 dt)
{
    menu_update(&game->menu, input, dt);
    switch (menu_get_action(&game->menu))
    {
    case MENU_ACTION_START_MATCH:
        start_match_from_menu(game);
        break;
    case MENU_ACTION_RESUME:
        game->phase = GAME_PHASE_MATCH;
        break;
    case MENU_ACTION_BACK_TO_MENU:
        return_to_main_menu(game);
        break;
    case MENU_ACTION_QUIT:
        game->quit_requested = true;
        break;
    case MENU_ACTION_NONE:
        break;
    }
}

static void update_victory(Game *game, const FrameInput *input, f32 dt)
{
    game->victory_time += dt;
    bool leaves = input->players[0].actions[ACTION_THRUST].pressed ||
                  input->players[1].actions[ACTION_THRUST].pressed || input->pause.pressed;
    if (leaves && game->victory_time >= VICTORY_SCENE_DURATION)
        return_to_main_menu(game);
}

void game_update(Game *game, const FrameInput *input, f32 dt)
{
    if (!game || !input)
        return;
    switch (game->phase)
    {
    case GAME_PHASE_MENU:
    case GAME_PHASE_PAUSED:
        update_menu(game, input, dt);
        break;
    case GAME_PHASE_VICTORY:
        update_victory(game, input, dt);
        break;
    case GAME_PHASE_MATCH:
        if (input->pause.pressed)
        {
            game->phase = GAME_PHASE_PAUSED;
            menu_set_state(&game->menu, MENU_STATE_PAUSE);
            break;
        }
        game_update_match(game, input, dt);
        break;
    }
}
