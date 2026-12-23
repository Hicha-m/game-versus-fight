#include <string.h>
#include <time.h>

#include "menu_internal.h"
#include "utils/log.h"

u32 menu_random_seed(MenuContext *menu)
{
    menu->rng_state = menu->rng_state * 1664525u + 1013904223u;
    return menu->rng_state;
}

bool menu_init(MenuContext *menu)
{
    if (!menu)
        return false;
    memset(menu, 0, sizeof(*menu));
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    menu->rng_state = (u32)now.tv_nsec ^ (u32)now.tv_sec;
    menu->current_state = MENU_STATE_MAIN;
    menu->is_solo = true;

    if (!config_load(&menu->config))
        log_warn("Failed to load config, using defaults");
    menu->selected_difficulty = menu->config.ai_difficulty;
    menu->arena_options = arena_options_default();
    menu->arena_options.seed = menu_random_seed(menu);
    return true;
}

void menu_shutdown(MenuContext *menu)
{
    if (menu && !config_save(&menu->config))
        log_warn("Failed to save config");
}

MenuAction menu_get_action(MenuContext *menu)
{
    MenuAction action = menu->pending_action;
    menu->pending_action = MENU_ACTION_NONE;
    return action;
}

void menu_set_state(MenuContext *menu, MenuState state)
{
    bool leaves_settings = menu->current_state == MENU_STATE_OPTIONS_KEYBINDS ||
                           menu->current_state == MENU_STATE_OPTIONS_AUDIO;
    if (leaves_settings)
        config_save(&menu->config);
    menu->capturing_key = false;
    menu->current_state = state;
    menu->selected_option = state == MENU_STATE_DIFFICULTY ? (i32)menu->config.ai_difficulty : 0;
    menu->selection_timer = 0;
    if (state == MENU_STATE_ARENA_SEED)
        menu->arena_options.seed = menu_random_seed(menu);
}

MenuState menu_get_state(const MenuContext *menu)
{
    return menu ? menu->current_state : MENU_STATE_MAIN;
}

i32 menu_get_selected_option(const MenuContext *menu)
{
    return menu ? menu->selected_option : 0;
}

const GameConfig *menu_get_config(const MenuContext *menu)
{
    return menu ? &menu->config : NULL;
}

static void navigate(MenuContext *menu, const MenuScreen *screen, const InputState *actions)
{
    i32 count = screen->option_count;
    if (count == 0)
        return;
    if (actions[ACTION_DOWN].pressed)
        menu->selected_option = (menu->selected_option + 1) % count;
    if (actions[ACTION_UP].pressed)
        menu->selected_option = (menu->selected_option + count - 1) % count;
}

static bool wants_back(const MenuScreen *screen, const FrameInput *input)
{
    const InputState *actions = input->players[0].actions;
    return (screen->back_inputs & BACK_ON_THROW && actions[ACTION_THROW].pressed) ||
           (screen->back_inputs & BACK_ON_LEFT && actions[ACTION_LEFT].pressed) ||
           (screen->back_inputs & BACK_ON_PAUSE && input->pause.pressed);
}

static void go_back(MenuContext *menu, const MenuScreen *screen)
{
    if (screen->back)
        screen->back(menu);
    else
        menu_set_state(menu, screen->back_state);
}

void menu_update(MenuContext *menu, const FrameInput *input, f32 dt)
{
    if (!menu || !input)
        return;
    const MenuScreen *screen = menu_screen(menu->current_state);
    const InputState *actions = input->players[0].actions;
    menu->selection_timer += dt;

    if (screen->capture_input && screen->capture_input(menu, input))
        return;
    navigate(menu, screen, actions);
    if (screen->adjust)
        screen->adjust(menu, input);
    if (actions[ACTION_JUMP].pressed || actions[ACTION_THRUST].pressed)
        screen->confirm(menu);
    if (wants_back(screen, input))
        go_back(menu, screen);
}
