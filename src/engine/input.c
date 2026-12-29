#include <string.h>

#include "engine/input.h"
#include "engine_internal.h"

static InputState sample_key(const Engine *engine, const bool *keys, u16 key, bool was_down)
{
    bool pressed = engine->key_events[key];
    bool down = keys[key] || pressed;
    return (InputState){.down = down, .pressed = pressed, .released = was_down && !down};
}

void engine_sample_keyboard(Engine *engine, const bool *keys, FrameInput *out_input)
{
    const FrameInput *previous = &engine->previous_input;
    for (i32 player = 0; player < MAX_PLAYERS; player++)
        for (i32 action = 0; action < ACTION_COUNT; action++)
            out_input->players[player].actions[action] =
                sample_key(engine, keys, engine->keybinds[player][action],
                           previous->players[player].actions[action].down);
    out_input->pause = sample_key(engine, keys, KEY_CODE_ESCAPE, previous->pause.down);
    engine->previous_input = *out_input;
}

static void clear_edge(InputState *state)
{
    state->pressed = false;
    state->released = false;
}

void input_clear_edges(FrameInput *input)
{
    if (!input)
        return;
    for (i32 player = 0; player < MAX_PLAYERS; player++)
        for (i32 action = 0; action < ACTION_COUNT; action++)
            clear_edge(&input->players[player].actions[action]);
    clear_edge(&input->pause);
    input->key_pressed = 0;
}

static void accumulate(InputState *accumulated, const InputState *sampled)
{
    accumulated->pressed = accumulated->pressed || sampled->pressed;
    accumulated->down = sampled->down || accumulated->pressed;
    accumulated->released = accumulated->released || sampled->released;
}

void input_accumulate_frame(FrameInput *accumulated, const FrameInput *sampled)
{
    if (!accumulated || !sampled)
        return;
    for (i32 player = 0; player < MAX_PLAYERS; player++)
        for (i32 action = 0; action < ACTION_COUNT; action++)
            accumulate(&accumulated->players[player].actions[action],
                       &sampled->players[player].actions[action]);
    accumulate(&accumulated->pause, &sampled->pause);
    if (sampled->key_pressed)
        accumulated->key_pressed = sampled->key_pressed;
    accumulated->quit_requested = accumulated->quit_requested || sampled->quit_requested;
}

void input_reset_frame(FrameInput *input)
{
    if (input)
        memset(input, 0, sizeof(*input));
}
