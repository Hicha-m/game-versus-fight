#include <stdlib.h>
#include <string.h>

#include "engine/engine.h"
#include "engine_internal.h"
#include "utils/log.h"

#define FRAME_DURATION_NS 16666667ull

static bool open_window(Engine *engine, const EngineConfig *config)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;
    engine->window = SDL_CreateWindow(config->title, config->window_width, config->window_height,
                                      config->fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    if (!engine->window)
        return false;
    engine->renderer = SDL_CreateRenderer(engine->window, NULL);
    return engine->renderer != NULL;
}

Engine *engine_create(const EngineConfig *config)
{
    if (!config)
        return NULL;
    Engine *engine = calloc(1, sizeof(*engine));
    if (!engine)
        return NULL;
    if (!open_window(engine, config))
    {
        log_error("Could not open the game window: %s", SDL_GetError());
        engine_destroy(engine);
        return NULL;
    }
    engine->vsync = SDL_SetRenderVSync(engine->renderer, 1);
    engine_audio_start(engine);
    engine->running = true;
    return engine;
}

void engine_destroy(Engine *engine)
{
    if (!engine)
        return;
    if (engine->audio)
        SDL_DestroyAudioStream(engine->audio);
    if (engine->renderer)
        SDL_DestroyRenderer(engine->renderer);
    if (engine->window)
        SDL_DestroyWindow(engine->window);
    SDL_Quit();
    free(engine);
}

bool engine_is_running(const Engine *engine)
{
    return engine && engine->running;
}

void engine_request_stop(Engine *engine)
{
    if (engine)
        engine->running = false;
}

static bool is_window_fullscreen(const Engine *engine)
{
    return (SDL_GetWindowFlags(engine->window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void engine_set_fullscreen(Engine *engine, bool enabled)
{
    if (!engine || is_window_fullscreen(engine) == enabled)
        return;
    if (!SDL_SetWindowFullscreen(engine->window, enabled))
        log_error("Could not change fullscreen mode: %s", SDL_GetError());
}

static void handle_event(Engine *engine, const SDL_Event *event, FrameInput *out_input)
{
    if (event->type == SDL_EVENT_QUIT)
    {
        out_input->quit_requested = true;
        engine->running = false;
    }
    if (event->type != SDL_EVENT_KEY_DOWN || event->key.repeat)
        return;
    out_input->key_pressed = (u16)event->key.scancode;
    if (event->key.scancode < KEY_CODE_LIMIT)
        engine->key_events[event->key.scancode] = true;
}

void engine_poll_input(Engine *engine, FrameInput *out_input)
{
    if (!engine || !out_input)
        return;
    engine->frame_start = SDL_GetTicksNS();
    input_reset_frame(out_input);
    memset(engine->key_events, 0, sizeof(engine->key_events));
    SDL_Event event;
    while (SDL_PollEvent(&event))
        handle_event(engine, &event, out_input);
    engine_sample_keyboard(engine, SDL_GetKeyboardState(NULL), out_input);
}

void *engine_get_window_handle(Engine *engine)
{
    return engine ? engine->window : NULL;
}

void *engine_get_renderer_handle(Engine *engine)
{
    return engine ? engine->renderer : NULL;
}

u64 engine_now_counter(void)
{
    return SDL_GetPerformanceCounter();
}

f64 engine_counter_seconds(u64 counter_delta)
{
    return (f64)counter_delta / (f64)SDL_GetPerformanceFrequency();
}

static bool are_valid_keys(const u16 keys[ACTION_COUNT])
{
    for (i32 action = 0; action < ACTION_COUNT; action++)
        if (keys[action] >= KEY_CODE_LIMIT)
            return false;
    return true;
}

void engine_set_keys(Engine *engine, i32 player, const u16 keys[ACTION_COUNT])
{
    if (engine && keys && are_valid_keys(keys))
        memcpy(engine->keybinds[player], keys, sizeof(engine->keybinds[player]));
}

void engine_end_frame(Engine *engine)
{
    if (!engine || engine->vsync)
        return;
    u64 elapsed = SDL_GetTicksNS() - engine->frame_start;
    if (elapsed < FRAME_DURATION_NS)
        SDL_DelayNS(FRAME_DURATION_NS - elapsed);
}
