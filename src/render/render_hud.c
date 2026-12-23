#include "render_internal.h"

#include <stdio.h>

#define HUD_TEXT_SCALE 2.0f
#define ARROW_SCALE 3.0f
#define ARROW_MARGIN 24.0f
#define ARROW_Y 48.0f

static const char *push_label(i32 direction)
{
    if (direction == 0)
        return "DUEL";
    return direction > 0 ? "P1 >>>" : "<<< P2";
}

static void render_push_arrow(SDL_Renderer *renderer, i32 direction)
{
    bool right = direction > 0;
    SDL_Color color = player_colors[right ? 0 : 1];
    SDL_Texture *texture = assets_get_texture(right ? ASSET_TEX_GO_RIGHT : ASSET_TEX_GO_LEFT);
    if (!texture)
    {
        draw_text(renderer, right ? WINDOW_WIDTH - 160.0f : ARROW_MARGIN, ARROW_Y, ARROW_SCALE,
                  right ? "GO >>>" : "<<< GO", color);
        return;
    }
    SDL_FRect target = {ARROW_MARGIN, ARROW_Y, texture->w * ARROW_SCALE, texture->h * ARROW_SCALE};
    if (right)
        target.x = WINDOW_WIDTH - ARROW_MARGIN - target.w;
    SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
    SDL_RenderTexture(renderer, texture, NULL, &target);
}

void render_hud(SDL_Renderer *renderer, const Game *game)
{
    char status[96];
    snprintf(status, sizeof(status), "ROOM %d/%d  SEED %u  %s", game->arena.current_room + 1,
             game->arena.room_count, game->arena_options.seed,
             push_label(game->room_push_direction));
    draw_text(renderer, 16, 16, HUD_TEXT_SCALE, status, color_white);
    if (game->room_push_direction != 0)
        render_push_arrow(renderer, game->room_push_direction);
}
