#ifndef ENGINE_INTERNAL_H
#define ENGINE_INTERNAL_H

#include <SDL3/SDL.h>
#include "engine/engine.h"

struct Engine
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    bool running;
    bool vsync;
    u64 frame_start;

    SDL_AudioStream *audio;
    u64 audio_sample;
    i32 effect_samples;
    f32 effect_frequency;

    u16 keybinds[MAX_PLAYERS][ACTION_COUNT];
    bool key_events[KEY_CODE_LIMIT];
    FrameInput previous_input;
};

void engine_audio_start(Engine *engine);
void engine_sample_keyboard(Engine *engine, const bool *keys, FrameInput *out_input);

#endif
