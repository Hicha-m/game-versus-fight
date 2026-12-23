#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config_internal.h"

#define MAX_NESTING 8
#define MAX_TOKEN_LENGTH 64
#define KEY_PREFIX "key_"

typedef struct ConfigNumber
{
    f64 value;
    bool is_boolean;
} ConfigNumber;

typedef struct ConfigParser
{
    const char *cursor;
    GameConfig *config;
} ConfigParser;

static bool parse_object(ConfigParser *parser, const char *section, i32 depth);

static void skip_spaces(ConfigParser *parser)
{
    while (isspace((unsigned char)*parser->cursor))
        parser->cursor++;
}

static bool accept(ConfigParser *parser, char expected)
{
    skip_spaces(parser);
    if (*parser->cursor != expected)
        return false;
    parser->cursor++;
    return true;
}

static bool copy_token(char out[MAX_TOKEN_LENGTH], const char *begin, size_t length)
{
    if (length >= MAX_TOKEN_LENGTH)
        return false;
    memcpy(out, begin, length);
    out[length] = 0;
    return true;
}

static bool parse_string(ConfigParser *parser, char out[MAX_TOKEN_LENGTH])
{
    if (!accept(parser, '"'))
        return false;
    const char *begin = parser->cursor;
    while (*parser->cursor && *parser->cursor != '"')
    {
        if ((unsigned char)*parser->cursor < ' ' || *parser->cursor == '\\')
            return false;
        parser->cursor++;
    }
    size_t length = (size_t)(parser->cursor - begin);
    return accept(parser, '"') && copy_token(out, begin, length);
}

static bool parse_number(ConfigParser *parser, ConfigNumber *out)
{
    const char *begin = parser->cursor;
    while (*parser->cursor && !strchr(",}", *parser->cursor) &&
           !isspace((unsigned char)*parser->cursor))
        parser->cursor++;
    size_t length = (size_t)(parser->cursor - begin);
    char token[MAX_TOKEN_LENGTH];
    if (length == 0 || !copy_token(token, begin, length))
        return false;

    bool is_true = strcmp(token, "true") == 0;
    if (is_true || strcmp(token, "false") == 0)
    {
        *out = (ConfigNumber){.value = is_true, .is_boolean = true};
        return true;
    }
    char *end = NULL;
    errno = 0;
    *out = (ConfigNumber){.value = strtod(token, &end)};
    return errno == 0 && *end == 0 && isfinite(out->value);
}

static bool is_integer_between(ConfigNumber number, i32 lowest, i32 highest)
{
    return !number.is_boolean && number.value >= lowest && number.value <= highest &&
           floor(number.value) == number.value;
}

static bool assign_audio(GameConfig *config, const char *key, ConfigNumber number)
{
    const struct
    {
        const char *key;
        f32 *volume;
    } volumes[] = {{"master_volume", &config->master_volume},
                   {"music_volume", &config->music_volume},
                   {"sfx_volume", &config->sfx_volume}};
    if (number.is_boolean || number.value < 0 || number.value > 1)
        return false;
    for (size_t i = 0; i < sizeof(volumes) / sizeof(volumes[0]); i++)
    {
        if (strcmp(key, volumes[i].key) != 0)
            continue;
        *volumes[i].volume = (f32)number.value;
        return true;
    }
    return false;
}

static bool assign_gameplay(GameConfig *config, const char *key, ConfigNumber number)
{
    if (strcmp(key, "fullscreen") == 0 && (number.value == 0 || number.value == 1))
    {
        config->fullscreen = number.value != 0;
        return true;
    }
    if (strcmp(key, "ai_difficulty") == 0 &&
        is_integer_between(number, AI_DIFFICULTY_EASY, AI_DIFFICULTY_EXPERT))
    {
        config->ai_difficulty = (AIDifficulty)number.value;
        return true;
    }
    return false;
}

static bool assign_keybind(PlayerKeybindConfig *keybinds, const char *key, ConfigNumber number)
{
    size_t prefix_length = strlen(KEY_PREFIX);
    if (strncmp(key, KEY_PREFIX, prefix_length) != 0)
        return false;
    char *end = NULL;
    errno = 0;
    long action = strtol(key + prefix_length, &end, 10);
    if (errno || end == key + prefix_length || *end || action < 0 || action >= ACTION_COUNT ||
        !is_integer_between(number, 1, KEY_CODE_LIMIT - 1))
        return false;
    keybinds->keys[action] = (u16)number.value;
    return true;
}

static bool assign_number(GameConfig *config, const char *section, const char *key,
                          ConfigNumber number)
{
    if (strcmp(section, "audio") == 0)
        return assign_audio(config, key, number);
    if (strcmp(section, "gameplay") == 0)
        return assign_gameplay(config, key, number);
    if (strcmp(section, "player1") == 0)
        return assign_keybind(&config->keybinds[0], key, number);
    if (strcmp(section, "player2") == 0)
        return assign_keybind(&config->keybinds[1], key, number);
    return false;
}

static bool parse_member(ConfigParser *parser, const char *section, i32 depth)
{
    char key[MAX_TOKEN_LENGTH];
    if (!parse_string(parser, key) || !accept(parser, ':'))
        return false;
    skip_spaces(parser);
    if (*parser->cursor == '{')
        return parse_object(parser, key, depth + 1);
    if (*parser->cursor == '"')
    {
        char ignored_version[MAX_TOKEN_LENGTH];
        return parse_string(parser, ignored_version) && strcmp(key, "version") == 0;
    }
    ConfigNumber number;
    return parse_number(parser, &number) && assign_number(parser->config, section, key, number);
}

static bool parse_object(ConfigParser *parser, const char *section, i32 depth)
{
    if (depth > MAX_NESTING || !accept(parser, '{'))
        return false;
    if (accept(parser, '}'))
        return true;
    do
    {
        if (!parse_member(parser, section, depth))
            return false;
    } while (accept(parser, ','));
    return accept(parser, '}');
}

bool config_parse(const char *text, GameConfig *out_config)
{
    ConfigParser parser = {text, out_config};
    if (!parse_object(&parser, "", 0))
        return false;
    skip_spaces(&parser);
    return *parser.cursor == 0;
}
