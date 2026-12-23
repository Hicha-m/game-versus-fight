#include "render_internal.h"

#include "core/constants.h"
#include "utils/log.h"

static const SDL_Color clear_color = {24, 24, 31, 255};
static const SDL_Color pause_shade = {0, 0, 0, 150};

static SDL_Renderer *get_renderer(Engine *engine)
{
    return (SDL_Renderer *)engine_get_renderer_handle(engine);
}

bool render_init(RenderContext *render, Engine *engine)
{
    if (!render || !engine)
        return false;
    *render = (RenderContext){0};
    render_camera_reset(render);
    SDL_Renderer *renderer = get_renderer(engine);
    if (!renderer)
        return true;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    if (assets_init(renderer) != GAME_OK)
        log_warn("render_init: assets_init failed, will use fallback rendering");
    return true;
}

void render_shutdown(RenderContext *render)
{
    (void)render;
    assets_shutdown();
}

static void render_world(RenderContext *render, SDL_Renderer *renderer, const Game *game)
{
    const Room *room = arena_get_current_room_const(&game->arena);
    if (!room)
        return;
    render_camera_update(render, game);
    RenderView view = {renderer, render->camera};
    SDL_SetRenderScale(renderer, view.camera.zoom, view.camera.zoom);
    render_backdrop(&view, room->theme);
    render_tiles(&view, room);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (!render->corpse_hidden[i])
            render_fighter(&view, &game->combat.fighters[i], room, player_colors[i]);
    render_loose_swords(&view, &game->combat, room);
    if (render->debug_draw)
        for (i32 i = 0; i < MAX_PLAYERS; i++)
            if (game->combat.fighters[i].state.alive)
                render_fighter_bounds(&view, &game->combat.fighters[i]);
    SDL_SetRenderScale(renderer, 1, 1);
}

static void render_pause(RenderContext *render, SDL_Renderer *renderer, const Game *game)
{
    render_world(render, renderer, game);
    draw_rect(renderer, (SDL_FRect){0, 0, WINDOW_WIDTH, WINDOW_HEIGHT}, pause_shade);
    render_menu(renderer, &game->menu);
}

void render_frame(RenderContext *render, Engine *engine, const Game *game)
{
    if (!render || !engine || !game)
        return;
    SDL_Renderer *renderer = get_renderer(engine);
    if (!renderer)
        return;
    SDL_SetRenderScale(renderer, 1, 1);
    draw_set_color(renderer, clear_color);
    SDL_RenderClear(renderer);
    switch (game->phase)
    {
    case GAME_PHASE_MENU:
        render_menu(renderer, &game->menu);
        break;
    case GAME_PHASE_PAUSED:
        render_pause(render, renderer, game);
        break;
    case GAME_PHASE_VICTORY:
        render_victory_screen(renderer, game, game->victory_winner_index);
        break;
    default:
        render_world(render, renderer, game);
        render_hud(renderer, game);
        break;
    }
    SDL_RenderPresent(renderer);
}
