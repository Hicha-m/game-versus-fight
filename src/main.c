#include "core/constants.h"
#include "core/types.h"
#include "engine/engine.h"
#include "game/config.h"
#include "game/game.h"
#include "render/render.h"
#include "utils/log.h"

#define MAX_FRAME_SECONDS 0.25

typedef struct App
{
    Engine *engine;
    RenderContext render;
    Game game;
    FrameInput input;
    f64 accumulator;
    u64 last_counter;
    bool fullscreen;
} App;

static bool app_start(App *app)
{
    GameConfig config;
    if (!config_load(&config))
        log_warn("config_load failed, using default display settings");
    app->fullscreen = config.fullscreen;
    app->engine = engine_create(&(EngineConfig){.title = WINDOW_TITLE,
                                                .window_width = WINDOW_WIDTH,
                                                .window_height = WINDOW_HEIGHT,
                                                .fullscreen = config.fullscreen});
    if (!app->engine)
        return false;
    if (!render_init(&app->render, app->engine))
    {
        log_error("render_init failed");
        engine_destroy(app->engine);
        return false;
    }
    if (!game_init(&app->game))
    {
        log_error("game_init failed");
        render_shutdown(&app->render);
        engine_destroy(app->engine);
        return false;
    }
    app->last_counter = engine_now_counter();
    return true;
}

static void app_stop(App *app)
{
    game_shutdown(&app->game);
    render_shutdown(&app->render);
    engine_destroy(app->engine);
}

static void apply_settings(App *app)
{
    const MenuContext *menu = &app->game.menu;
    if (!menu->capturing_key)
        for (i32 player = 0; player < MAX_PLAYERS; player++)
            engine_set_keys(app->engine, player, menu->config.keybinds[player].keys);
    if (app->fullscreen == menu->config.fullscreen)
        return;
    app->fullscreen = menu->config.fullscreen;
    engine_set_fullscreen(app->engine, app->fullscreen);
}

static void advance_clock(App *app)
{
    u64 now = engine_now_counter();
    f64 elapsed = engine_counter_seconds(now - app->last_counter);
    app->last_counter = now;
    app->accumulator += elapsed < MAX_FRAME_SECONDS ? elapsed : MAX_FRAME_SECONDS;
}

static void collect_input(App *app)
{
    FrameInput sampled = {0};
    engine_poll_input(app->engine, &sampled);
    input_accumulate_frame(&app->input, &sampled);
    if (sampled.key_pressed == KEY_CODE_F3)
        app->render.debug_draw = !app->render.debug_draw;
    if (sampled.key_pressed == KEY_CODE_F11)
        app->game.menu.config.fullscreen = !app->game.menu.config.fullscreen;
}

static void run_simulation(App *app)
{
    while (app->accumulator >= FIXED_DT)
    {
        game_update(&app->game, &app->input, FIXED_DT);
        app->accumulator -= FIXED_DT;
        input_clear_edges(&app->input);
    }
}

static void present_frame(App *app)
{
    const GameConfig *config = &app->game.menu.config;
    engine_audio_update(app->engine, config->master_volume, config->music_volume,
                        config->sfx_volume, app->game.phase == GAME_PHASE_MATCH,
                        app->game.audio_events);
    app->game.audio_events = 0;
    render_frame(&app->render, app->engine, &app->game);
    engine_end_frame(app->engine);
}

int main(void)
{
    static App app;
    if (!app_start(&app))
        return 1;
    while (engine_is_running(app.engine))
    {
        apply_settings(&app);
        advance_clock(&app);
        collect_input(&app);
        run_simulation(&app);
        present_frame(&app);
        if (game_is_quit_requested(&app.game))
            engine_request_stop(app.engine);
    }
    app_stop(&app);
    return 0;
}
