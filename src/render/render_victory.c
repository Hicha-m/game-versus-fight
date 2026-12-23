#include "render_internal.h"

#include <math.h>
#include <stdio.h>

#define CENTER_X (WINDOW_WIDTH / 2.0f)
#define ENDING_DURATION 4.0f
#define SWALLOW_TIME 1.8f
#define WORM_TURN_TIME 2.4f
#define WORM_SEGMENTS 22
#define SPECTATORS 45
#define ARENA_FLOOR_Y 580.0f
#define RUNNER_ZOOM 3.0f
#define RUNNER_SPEED 55.0f
#define RUNNER_STRIDE_SPEED 260.0f

static const SDL_Color stat_color = {120, 200, 250, 255};
static const SDL_Color worm_bone = {240, 224, 172, 255};

static void render_worm_segment(SDL_Renderer *renderer, f32 x, f32 y, i32 index)
{
    SDL_Color color = {index % 2 ? 210 : 190, 84, 136, 255};
    for (i32 band = 0; band < 76; band += 4)
    {
        f32 relative = (band - 37.5f) / 37.5f;
        f32 half = 26 * sqrtf(fmaxf(0, 1 - relative * relative));
        draw_rect(renderer, (SDL_FRect){x + 26 - half, y + band, half * 2, 4}, color);
    }
}

static void render_worm_head(SDL_Renderer *renderer, f32 x, f32 y)
{
    draw_rect(renderer, (SDL_FRect){x - 25, y + 20, 35, 45}, (SDL_Color){43, 17, 34, 255});
    draw_rect(renderer, (SDL_FRect){x + 12, y - 30, 9, 35}, worm_bone);
    draw_rect(renderer, (SDL_FRect){x + 5, y + 10, 7, 7}, worm_bone);
}

static void render_worm(SDL_Renderer *renderer, f32 time)
{
    f32 head = WINDOW_WIDTH + 180 - fminf(time, WORM_TURN_TIME) * 400 +
               fmaxf(0, time - WORM_TURN_TIME) * 1000;
    for (i32 i = 0; i < WORM_SEGMENTS; i++)
    {
        f32 x = head + i * 44;
        f32 y = 475 + sinf(time * 4 + i * 0.3f) * 18;
        render_worm_segment(renderer, x, y, i);
        if (i == 0)
            render_worm_head(renderer, x, y);
    }
}

static void render_spectators(SDL_Renderer *renderer, f32 time)
{
    for (i32 i = 0; i < SPECTATORS; i++)
    {
        SDL_Color color = {(u8)(160 + i % 3 * 25), (u8)(85 + i % 4 * 14), 65, 255};
        draw_rect(renderer, (SDL_FRect){i * 30.0f, 610 + sinf(time * 10 + i) * 5, 9, 30}, color);
    }
}

static void render_runner(SDL_Renderer *renderer, f32 time, i32 winner_index)
{
    const Clip *clip = clip_get(CLIP_RUN);
    i32 index = clip_frame_index(clip_definition(CLIP_RUN), clip->frame_count,
                                 (ClipCursor){.distance = time * RUNNER_STRIDE_SPEED});
    const ClipFrame *frame = clip_get_frame(CLIP_RUN, index);
    SDL_FPoint feet = {CENTER_X + time * RUNNER_SPEED, ARENA_FLOOR_Y};
    if (!frame)
    {
        draw_rect(renderer, (SDL_FRect){feet.x - 24, feet.y - 96, 48, 96},
                  player_colors[winner_index]);
        return;
    }
    RenderView view = {renderer, {.zoom = RUNNER_ZOOM}};
    SpritePlacement placement = {.world = {feet.x / RUNNER_ZOOM, feet.y / RUNNER_ZOOM},
                                 .origin = {clip->body_x, (f32)frame->bottom}};
    SDL_SetRenderScale(renderer, RUNNER_ZOOM, RUNNER_ZOOM);
    draw_sprite(&view, frame, placement, player_colors[winner_index]);
    SDL_SetRenderScale(renderer, 1, 1);
}

static void render_ending(SDL_Renderer *renderer, f32 time, i32 winner_index)
{
    draw_rect(renderer, (SDL_FRect){0, 0, WINDOW_WIDTH, WINDOW_HEIGHT},
              (SDL_Color){57, 28, 50, 255});
    draw_rect(renderer, (SDL_FRect){0, ARENA_FLOOR_Y, WINDOW_WIDTH, 140},
              (SDL_Color){155, 126, 43, 255});
    if (time < SWALLOW_TIME)
        render_runner(renderer, time, winner_index);
    render_worm(renderer, time);
    render_spectators(renderer, time);
    draw_text_centered(renderer, CENTER_X, 150, 4, "THE FINAL RUN", player_colors[winner_index]);
}

static void render_winner_banner(SDL_Renderer *renderer, SDL_Color color)
{
    const f32 scale = 3;
    SDL_Texture *texture = assets_get_texture(ASSET_TEX_WINNER);
    if (!texture)
        return;
    SDL_FRect target = {CENTER_X - texture->w * scale * 0.5f, 40, texture->w * scale,
                        texture->h * scale};
    SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
    SDL_RenderTexture(renderer, texture, NULL, &target);
}

static void render_statistics(SDL_Renderer *renderer, const MatchStats *stats, i32 winner_index)
{
    const struct
    {
        const char *name;
        i32 value;
    } rows[] = {
        {"Rounds Won", stats->wins[winner_index]},
        {"Total Kills", stats->kills[winner_index]},
        {"Opponent Disarms", stats->disarms[winner_index]},
        {"Rooms Conquered", stats->room_progress},
    };
    for (i32 i = 0; i < (i32)SDL_arraysize(rows); i++)
    {
        char line[64];
        snprintf(line, sizeof(line), "%s: %d", rows[i].name, rows[i].value);
        draw_text_centered(renderer, CENTER_X, 340.0f + i * 44, 2, line, stat_color);
    }
}

void render_victory_screen(SDL_Renderer *renderer, const Game *game, i32 winner_index)
{
    if (!renderer || !game || winner_index < 0 || winner_index >= MAX_PLAYERS)
        return;
    if (game->victory_time < ENDING_DURATION)
    {
        render_ending(renderer, game->victory_time, winner_index);
        return;
    }
    SDL_Color color = player_colors[winner_index];
    render_winner_banner(renderer, color);
    draw_text_centered(renderer, CENTER_X, 250, 4,
                       winner_index == 0 ? "PLAYER 1 WINS!" : "PLAYER 2 WINS!", color);
    render_statistics(renderer, &game->match_stats, winner_index);
    draw_rect(renderer, (SDL_FRect){CENTER_X - 110, WINDOW_HEIGHT - 110.0f, 220, 50},
              (SDL_Color){198, 62, 48, 255});
    draw_text_centered(renderer, CENTER_X, WINDOW_HEIGHT - 93.0f, 2, "CONTINUE", color_white);
}
