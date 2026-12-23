#include "render_internal.h"

#include <math.h>
#include <string.h>

const SDL_Color player_colors[MAX_PLAYERS] = {{255, 235, 0, 255}, {255, 142, 43, 255}};
const SDL_Color color_white = {245, 245, 245, 255};

void draw_set_color(SDL_Renderer *renderer, SDL_Color color)
{
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

void draw_rect(SDL_Renderer *renderer, SDL_FRect rect, SDL_Color color)
{
    draw_set_color(renderer, color);
    SDL_RenderFillRect(renderer, &rect);
}

void draw_text(SDL_Renderer *renderer, f32 x, f32 y, f32 scale, const char *text, SDL_Color color)
{
    SDL_SetRenderScale(renderer, scale, scale);
    draw_set_color(renderer, color);
    SDL_RenderDebugText(renderer, x / scale, y / scale, text);
    SDL_SetRenderScale(renderer, 1, 1);
}

void draw_text_centered(SDL_Renderer *renderer, f32 center_x, f32 y, f32 scale, const char *text,
                        SDL_Color color)
{
    f32 width = strlen(text) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    draw_text(renderer, center_x - width * 0.5f, y, scale, text, color);
}

f32 view_snap(const RenderView *view, f32 value)
{
    return roundf(value * view->camera.zoom) / view->camera.zoom;
}

SDL_FPoint view_from_world(const RenderView *view, f32 x, f32 y)
{
    return (SDL_FPoint){view_snap(view, x - view->camera.position.x),
                        view_snap(view, y - view->camera.position.y)};
}

void draw_world_rect(const RenderView *view, SDL_FRect rect, SDL_Color color)
{
    SDL_FPoint corner = view_from_world(view, rect.x, rect.y);
    draw_rect(view->renderer, (SDL_FRect){corner.x, corner.y, rect.w, rect.h}, color);
}

void draw_sprite(const RenderView *view, const ClipFrame *frame, SpritePlacement placement,
                 SDL_Color color)
{
    f32 left = placement.mirrored ? frame->width - placement.origin.x : placement.origin.x;
    SDL_FPoint corner = view_from_world(view, placement.world.x - left * SPRITE_PIXEL_SIZE,
                                        placement.world.y - placement.origin.y * SPRITE_PIXEL_SIZE);
    SDL_FRect target = {corner.x, corner.y, frame->width * SPRITE_PIXEL_SIZE,
                        frame->height * SPRITE_PIXEL_SIZE};
    SDL_Texture *texture = placement.mirrored ? frame->mirrored_texture : frame->texture;
    SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
    SDL_RenderTexture(view->renderer, texture, NULL, &target);
}
