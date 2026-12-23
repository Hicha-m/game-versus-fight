#include "menu_internal.h"
#include "utils/utils.h"

#define VOLUME_STEP 0.01f
#define THEME_COUNT 4
#define MAX_ARENA_DIFFICULTY 10

static void confirm_main(MenuContext *menu)
{
    if (menu->selected_option == 0)
        menu_set_state(menu, MENU_STATE_PLAY_MODE);
    else if (menu->selected_option == 1)
        menu_set_state(menu, MENU_STATE_OPTIONS);
    else
        menu->pending_action = MENU_ACTION_QUIT;
}

static void confirm_play_mode(MenuContext *menu)
{
    menu->is_solo = menu->selected_option == 0;
    menu_set_state(menu, menu->is_solo ? MENU_STATE_DIFFICULTY : MENU_STATE_ARENA_MODE);
}

static void confirm_difficulty(MenuContext *menu)
{
    menu->selected_difficulty = (AIDifficulty)menu->selected_option;
    menu->config.ai_difficulty = menu->selected_difficulty;
    menu_set_state(menu, MENU_STATE_ARENA_MODE);
}

static void confirm_options(MenuContext *menu)
{
    if (menu->selected_option == 0)
        menu_set_state(menu, MENU_STATE_OPTIONS_AUDIO);
    else if (menu->selected_option == 1)
        menu_set_state(menu, MENU_STATE_OPTIONS_KEYBINDS);
    else
    {
        menu->config.fullscreen = !menu->config.fullscreen;
        config_save(&menu->config);
    }
}

static void adjust_audio(MenuContext *menu, const FrameInput *input)
{
    f32 *volumes[] = {&menu->config.master_volume, &menu->config.music_volume,
                      &menu->config.sfx_volume};
    f32 *volume = volumes[menu->selected_option];
    if (input->players[0].actions[ACTION_RIGHT].down)
        *volume = clampf(*volume + VOLUME_STEP, 0, 1);
    if (input->players[0].actions[ACTION_LEFT].down)
        *volume = clampf(*volume - VOLUME_STEP, 0, 1);
}

static void ignore_confirm(MenuContext *menu)
{
    (void)menu;
}

static void bind_key(MenuContext *menu, u16 key)
{
    u16 *keys = menu->config.keybinds[menu->keybind_player].keys;
    u16 replaced = keys[menu->selected_option];
    for (i32 i = 0; i < ACTION_COUNT; i++)
        if (keys[i] == key)
            keys[i] = replaced;
    keys[menu->selected_option] = key;
}

static bool is_bindable(u16 key)
{
    return key > 0 && key < KEY_CODE_LIMIT && key != KEY_CODE_ESCAPE && key != KEY_CODE_F11;
}

static bool capture_keybind(MenuContext *menu, const FrameInput *input)
{
    if (!menu->capturing_key)
        return false;
    if (input->pause.pressed)
        menu->capturing_key = false;
    else if (is_bindable(input->key_pressed))
    {
        bind_key(menu, input->key_pressed);
        menu->capturing_key = false;
        config_save(&menu->config);
    }
    return true;
}

static void adjust_keybind_player(MenuContext *menu, const FrameInput *input)
{
    const InputState *actions = input->players[0].actions;
    if (actions[ACTION_LEFT].pressed || actions[ACTION_RIGHT].pressed)
        menu->keybind_player = 1 - menu->keybind_player;
}

static void confirm_keybind(MenuContext *menu)
{
    menu->capturing_key = true;
}

static void resume_match(MenuContext *menu)
{
    menu->pending_action = MENU_ACTION_RESUME;
}

static void confirm_pause(MenuContext *menu)
{
    menu->pending_action =
        menu->selected_option == 0 ? MENU_ACTION_RESUME : MENU_ACTION_BACK_TO_MENU;
}

static void adjust_arena_mode(MenuContext *menu, const FrameInput *input)
{
    (void)input;
    if (menu->selected_option < THEME_COUNT)
    {
        menu->arena_options.mode = ARENA_MODE_DEFAULT;
        menu->arena_options.theme = (ArenaTheme)menu->selected_option;
        return;
    }
    menu->arena_options.mode =
        menu->selected_option == THEME_COUNT ? ARENA_MODE_PROCEDURAL : ARENA_MODE_CORRIDOR;
}

static void confirm_start_match(MenuContext *menu)
{
    ArenaOptions *options = &menu->arena_options;
    if (options->mode != ARENA_MODE_DEFAULT)
        options->theme = (ArenaTheme)(options->seed % THEME_COUNT);
    menu->pending_action = MENU_ACTION_START_MATCH;
}

static void confirm_arena_mode(MenuContext *menu)
{
    if (menu->arena_options.mode == ARENA_MODE_PROCEDURAL)
        menu_set_state(menu, MENU_STATE_ARENA_DIFFICULTY);
    else if (menu->arena_options.mode == ARENA_MODE_CORRIDOR)
        menu_set_state(menu, MENU_STATE_ARENA_SEED);
    else
        confirm_start_match(menu);
}

static void adjust_arena_difficulty(MenuContext *menu, const FrameInput *input)
{
    i32 difficulty = menu->arena_options.difficulty;
    if (input->players[0].actions[ACTION_LEFT].pressed)
        difficulty = clamp(difficulty - 1, 0, MAX_ARENA_DIFFICULTY);
    if (input->players[0].actions[ACTION_RIGHT].pressed)
        difficulty = clamp(difficulty + 1, 0, MAX_ARENA_DIFFICULTY);
    menu->arena_options.difficulty = difficulty;
}

static void confirm_arena_difficulty(MenuContext *menu)
{
    menu_set_state(menu, MENU_STATE_ARENA_SEED);
}

static bool edit_seed(MenuContext *menu, const FrameInput *input)
{
    u32 *seed = &menu->arena_options.seed;
    u16 key = input->key_pressed;
    if (key == KEY_CODE_BACKSPACE)
    {
        *seed /= 10;
        return true;
    }
    if (key < KEY_CODE_DIGIT_1 || key > KEY_CODE_DIGIT_0)
        return false;
    u32 digit = (u32)(key - KEY_CODE_DIGIT_1 + 1) % 10;
    if (*seed <= (UINT32_MAX - digit) / 10)
        *seed = *seed * 10 + digit;
    return true;
}

static void adjust_seed(MenuContext *menu, const FrameInput *input)
{
    const InputState *actions = input->players[0].actions;
    if (actions[ACTION_LEFT].pressed || actions[ACTION_RIGHT].pressed ||
        actions[ACTION_UP].pressed || actions[ACTION_DOWN].pressed)
        menu->arena_options.seed = menu_random_seed(menu);
}

static void leave_seed(MenuContext *menu)
{
    bool procedural = menu->arena_options.mode == ARENA_MODE_PROCEDURAL;
    menu_set_state(menu, procedural ? MENU_STATE_ARENA_DIFFICULTY : MENU_STATE_ARENA_MODE);
}

static const MenuScreen screens[] = {
    [MENU_STATE_MAIN] = {.option_count = 3, .confirm = confirm_main},
    [MENU_STATE_PLAY_MODE] = {.option_count = 2,
                              .confirm = confirm_play_mode,
                              .back_inputs = BACK_ON_THROW | BACK_ON_LEFT,
                              .back_state = MENU_STATE_MAIN},
    [MENU_STATE_DIFFICULTY] = {.option_count = 4,
                               .confirm = confirm_difficulty,
                               .back_inputs = BACK_ON_THROW | BACK_ON_LEFT,
                               .back_state = MENU_STATE_PLAY_MODE},
    [MENU_STATE_OPTIONS] = {.option_count = 3,
                            .confirm = confirm_options,
                            .back_inputs = BACK_ON_THROW | BACK_ON_LEFT,
                            .back_state = MENU_STATE_MAIN},
    [MENU_STATE_OPTIONS_AUDIO] = {.option_count = 3,
                                  .adjust = adjust_audio,
                                  .confirm = ignore_confirm,
                                  .back_inputs = BACK_ON_THROW,
                                  .back_state = MENU_STATE_OPTIONS},
    [MENU_STATE_OPTIONS_KEYBINDS] = {.option_count = ACTION_COUNT,
                                     .capture_input = capture_keybind,
                                     .adjust = adjust_keybind_player,
                                     .confirm = confirm_keybind,
                                     .back_inputs = BACK_ON_THROW | BACK_ON_PAUSE,
                                     .back_state = MENU_STATE_OPTIONS},
    [MENU_STATE_PAUSE] = {.option_count = 2,
                          .confirm = confirm_pause,
                          .back_inputs = BACK_ON_PAUSE,
                          .back = resume_match},
    [MENU_STATE_ARENA_MODE] = {.option_count = THEME_COUNT + 2,
                               .adjust = adjust_arena_mode,
                               .confirm = confirm_arena_mode,
                               .back_inputs = BACK_ON_THROW,
                               .back_state = MENU_STATE_PLAY_MODE},
    [MENU_STATE_ARENA_DIFFICULTY] = {.adjust = adjust_arena_difficulty,
                                     .confirm = confirm_arena_difficulty,
                                     .back_inputs = BACK_ON_THROW,
                                     .back_state = MENU_STATE_ARENA_MODE},
    [MENU_STATE_ARENA_SEED] = {.capture_input = edit_seed,
                               .adjust = adjust_seed,
                               .confirm = confirm_start_match,
                               .back_inputs = BACK_ON_THROW,
                               .back = leave_seed},
};

const MenuScreen *menu_screen(MenuState state)
{
    return &screens[state];
}
