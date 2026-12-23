#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config_internal.h"
#include "utils/log.h"

#define CONFIG_TEMPORARY_FILENAME CONFIG_FILENAME ".tmp"
#define MAX_CONFIG_SIZE 8192

static const GameConfig default_config = {
    .master_volume = 0.8f,
    .music_volume = 0.7f,
    .sfx_volume = 0.9f,
    .keybinds = {{.keys = {[ACTION_RIGHT] = KEY_CODE_D,
                           [ACTION_LEFT] = KEY_CODE_A,
                           [ACTION_UP] = KEY_CODE_W,
                           [ACTION_DOWN] = KEY_CODE_S,
                           [ACTION_JUMP] = KEY_CODE_SPACE,
                           [ACTION_THRUST] = KEY_CODE_J,
                           [ACTION_THROW] = KEY_CODE_K}},
                 {.keys = {[ACTION_RIGHT] = KEY_CODE_ARROW_RIGHT,
                           [ACTION_LEFT] = KEY_CODE_ARROW_LEFT,
                           [ACTION_UP] = KEY_CODE_ARROW_UP,
                           [ACTION_DOWN] = KEY_CODE_ARROW_DOWN,
                           [ACTION_JUMP] = KEY_CODE_RETURN,
                           [ACTION_THRUST] = KEY_CODE_RIGHT_CTRL,
                           [ACTION_THROW] = KEY_CODE_RIGHT_SHIFT}}},
    .ai_difficulty = AI_DIFFICULTY_MEDIUM,
    .fullscreen = false,
};

void config_set_defaults(GameConfig *config)
{
    if (config)
        *config = default_config;
}

static bool is_valid_volume(f32 volume)
{
    return isfinite(volume) && volume >= 0 && volume <= 1;
}

bool config_validate(const GameConfig *config)
{
    if (!config || !is_valid_volume(config->master_volume) ||
        !is_valid_volume(config->music_volume) || !is_valid_volume(config->sfx_volume) ||
        config->ai_difficulty < AI_DIFFICULTY_EASY || config->ai_difficulty > AI_DIFFICULTY_EXPERT)
        return false;
    for (i32 player = 0; player < MAX_PLAYERS; player++)
        for (i32 action = 0; action < ACTION_COUNT; action++)
            if (config->keybinds[player].keys[action] >= KEY_CODE_LIMIT)
                return false;
    return true;
}

static bool read_text(FILE *file, char *buffer, size_t capacity)
{
    size_t size = fread(buffer, 1, capacity - 1, file);
    buffer[size] = 0;
    return !ferror(file) && feof(file) && !memchr(buffer, 0, size);
}

bool config_load(GameConfig *config)
{
    if (!config)
        return false;
    config_set_defaults(config);
    FILE *file = fopen(CONFIG_FILENAME, "rb");
    if (!file)
        return true;
    char text[MAX_CONFIG_SIZE + 1];
    bool readable = read_text(file, text, sizeof(text));
    fclose(file);

    GameConfig candidate = default_config;
    if (!readable || !config_parse(text, &candidate) || !config_validate(&candidate))
        return false;
    *config = candidate;
    return true;
}

static void write_keybinds(FILE *file, const char *name, const PlayerKeybindConfig *keybinds)
{
    fprintf(file, "    \"%s\": {\n", name);
    for (i32 i = 0; i < ACTION_COUNT; i++)
        fprintf(file, "      \"key_%d\": %d%s\n", i, keybinds->keys[i],
                i < ACTION_COUNT - 1 ? "," : "");
    fprintf(file, "    }");
}

static void write_config(FILE *file, const GameConfig *config)
{
    fprintf(file, "{\n  \"version\": \"1.0\",\n");
    fprintf(file, "  \"audio\": {\n");
    fprintf(file, "    \"master_volume\": %.2f,\n", config->master_volume);
    fprintf(file, "    \"music_volume\": %.2f,\n", config->music_volume);
    fprintf(file, "    \"sfx_volume\": %.2f\n  },\n", config->sfx_volume);
    fprintf(file, "  \"gameplay\": {\n");
    fprintf(file, "    \"ai_difficulty\": %d,\n", (i32)config->ai_difficulty);
    fprintf(file, "    \"fullscreen\": %s\n  },\n", config->fullscreen ? "true" : "false");
    fprintf(file, "  \"keybinds\": {\n");
    write_keybinds(file, "player1", &config->keybinds[0]);
    fprintf(file, ",\n");
    write_keybinds(file, "player2", &config->keybinds[1]);
    fprintf(file, "\n  }\n}\n");
}

bool config_save(const GameConfig *config)
{
    if (!config_validate(config))
    {
        log_warn("Config validation failed, not saving");
        return false;
    }
    FILE *file = fopen(CONFIG_TEMPORARY_FILENAME, "w");
    if (!file)
    {
        log_error("Could not open %s for writing", CONFIG_TEMPORARY_FILENAME);
        return false;
    }
    write_config(file, config);
    bool written = !ferror(file);
    written = fclose(file) == 0 && written;
    if (!written || rename(CONFIG_TEMPORARY_FILENAME, CONFIG_FILENAME) != 0)
    {
        remove(CONFIG_TEMPORARY_FILENAME);
        return false;
    }
    log_info("Config saved to %s", CONFIG_FILENAME);
    return true;
}
