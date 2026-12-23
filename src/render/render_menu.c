#include "render_internal.h"

#include <stdio.h>

#include "engine/input.h"

#define MENU_CENTER_X (WINDOW_WIDTH / 2.0f)
#define MENU_TITLE_Y 90.0f
#define MENU_ITEMS_Y 200.0f
#define MENU_ITEM_SPACING 56.0f
#define MENU_ITEM_HEIGHT 44.0f
#define MENU_ITEM_WIDTH 440.0f
#define MENU_LABEL_SIZE 100
#define MENU_MAX_LABELS 6

typedef struct MenuScreen
{
    const char *title;
    const char *labels[MENU_MAX_LABELS];
    const char *hint;
} MenuScreen;

static const SDL_Color item_color = {70, 66, 78, 255};
static const SDL_Color selected_color = {198, 62, 48, 255};
static const SDL_Color hint_color = {180, 180, 190, 255};

static const MenuScreen screens[] = {
    [MENU_STATE_MAIN] = {WINDOW_TITLE,
                         {"PLAY", "OPTIONS", "QUIT"},
                         "UP/DOWN: Move | SPACE/J: Select | K: Back | ESC: Quit"},
    [MENU_STATE_PLAY_MODE] = {"SELECT MODE",
                              {"SOLO", "MULTIPLAYER"},
                              "UP/DOWN: Choose | SPACE/J: Select | K: Back"},
    [MENU_STATE_DIFFICULTY] = {"SELECT DIFFICULTY",
                               {"EASY", "MEDIUM", "HARD", "EXPERT"},
                               "UP/DOWN: Choose | SPACE/J: Select | K: Back"},
    [MENU_STATE_OPTIONS] = {"OPTIONS",
                            {"AUDIO", "KEYBINDS", "TOGGLE FULLSCREEN"},
                            "UP/DOWN: Move | SPACE/J: Select | K: Back"},
    [MENU_STATE_OPTIONS_AUDIO] = {"AUDIO SETTINGS",
                                  {0},
                                  "UP/DOWN: Choose | LEFT/RIGHT: Adjust | K: Back"},
    [MENU_STATE_OPTIONS_KEYBINDS] =
        {NULL, {0}, "UP/DOWN: Action | LEFT/RIGHT: Player | Select: Rebind | Back: Return"},
    [MENU_STATE_PAUSE] = {"PAUSED",
                          {"RESUME", "BACK TO MENU"},
                          "UP/DOWN: Choose | SPACE/J: Select | ESC: Resume"},
    [MENU_STATE_ARENA_MODE] = {"ARENA",
                               {"CASTLE", "WILDS", "MINES", "CLOUDS", "PROCEDURAL", "CORRIDOR"},
                               "LEFT/RIGHT: Choose | SPACE/J: Select | K: Back"},
    [MENU_STATE_ARENA_DIFFICULTY] = {"ARENA DIFFICULTY",
                                     {0},
                                     "LEFT/RIGHT: Adjust | SPACE/J: Next | K: Back"},
    [MENU_STATE_ARENA_SEED] =
        {"ARENA SEED",
         {0},
         "DIGITS: Edit | BACKSPACE: Delete | ARROWS: Random | SPACE/J: Start | K: Back"},
};

static void render_item(SDL_Renderer *renderer, i32 index, i32 selected, const char *label)
{
    f32 y = MENU_ITEMS_Y + index * MENU_ITEM_SPACING;
    SDL_FRect box = {MENU_CENTER_X - MENU_ITEM_WIDTH * 0.5f, y, MENU_ITEM_WIDTH, MENU_ITEM_HEIGHT};
    draw_rect(renderer, box, index == selected ? selected_color : item_color);
    draw_text_centered(renderer, MENU_CENTER_X, y + 14, 2, label, color_white);
}

static void render_labels(SDL_Renderer *renderer, const MenuContext *menu, const MenuScreen *screen)
{
    for (i32 i = 0; i < MENU_MAX_LABELS && screen->labels[i]; i++)
        render_item(renderer, i, menu_get_selected_option(menu), screen->labels[i]);
}

static void render_audio_items(SDL_Renderer *renderer, const MenuContext *menu)
{
    const GameConfig *config = menu_get_config(menu);
    const char *const names[] = {"MASTER", "MUSIC", "SFX"};
    const f32 volumes[] = {config->master_volume, config->music_volume, config->sfx_volume};
    for (i32 i = 0; i < (i32)SDL_arraysize(names); i++)
    {
        char label[MENU_LABEL_SIZE];
        snprintf(label, sizeof(label), "%s: %d%%", names[i], (i32)(volumes[i] * 100.0f + 0.5f));
        render_item(renderer, i, menu_get_selected_option(menu), label);
    }
}

static void render_keybind_items(SDL_Renderer *renderer, const MenuContext *menu)
{
    static const char *const names[ACTION_COUNT] = {"RIGHT", "LEFT",   "UP",   "DOWN",
                                                    "JUMP",  "THRUST", "THROW"};
    char label[MENU_LABEL_SIZE];
    snprintf(label, sizeof(label), "PLAYER %d - %s", menu->keybind_player + 1,
             menu->capturing_key ? "PRESS A KEY (ESC CANCELS)" : "SELECT AN ACTION");
    draw_text_centered(renderer, MENU_CENTER_X, MENU_TITLE_Y, 3, label, color_white);
    for (i32 i = 0; i < ACTION_COUNT; i++)
    {
        SDL_Scancode code = (SDL_Scancode)menu->config.keybinds[menu->keybind_player].keys[i];
        snprintf(label, sizeof(label), "%s: %s", names[i], SDL_GetScancodeName(code));
        render_item(renderer, i, menu_get_selected_option(menu), label);
    }
}

static void render_value(SDL_Renderer *renderer, const char *format, u32 value)
{
    char label[MENU_LABEL_SIZE];
    snprintf(label, sizeof(label), format, value);
    draw_text_centered(renderer, MENU_CENTER_X, MENU_ITEMS_Y, 3, label, player_colors[0]);
}

static void render_screen_values(SDL_Renderer *renderer, const MenuContext *menu, MenuState state)
{
    switch (state)
    {
    case MENU_STATE_OPTIONS_AUDIO:
        render_audio_items(renderer, menu);
        break;
    case MENU_STATE_OPTIONS_KEYBINDS:
        render_keybind_items(renderer, menu);
        break;
    case MENU_STATE_ARENA_DIFFICULTY:
        render_value(renderer, "DIFFICULTY: %u / 10", (u32)menu->arena_options.difficulty);
        break;
    case MENU_STATE_ARENA_SEED:
        render_value(renderer, "SEED: %u", menu->arena_options.seed);
        break;
    default:
        break;
    }
}

void render_menu(SDL_Renderer *renderer, const MenuContext *menu)
{
    if (!renderer || !menu)
        return;
    MenuState state = menu_get_state(menu);
    if ((size_t)state >= SDL_arraysize(screens))
        return;
    const MenuScreen *screen = &screens[state];
    if (screen->title)
        draw_text_centered(renderer, MENU_CENTER_X, MENU_TITLE_Y, 4, screen->title,
                           player_colors[0]);
    render_labels(renderer, menu, screen);
    render_screen_values(renderer, menu, state);
    draw_text_centered(renderer, MENU_CENTER_X, WINDOW_HEIGHT - 40.0f, 1.5f, screen->hint,
                       hint_color);
}
