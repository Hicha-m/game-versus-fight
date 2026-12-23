#ifndef RENDER_INTERNAL_H
#define RENDER_INTERNAL_H

#include <SDL3/SDL.h>
#include "assets_private.h"
#include "clips.h"
#include "fighter_pose.h"
#include "render/render.h"
#include "ui/menu.h"

#define SPRITE_PIXEL_SIZE 1.5f

typedef struct RenderView
{
    SDL_Renderer *renderer;
    Camera camera;
} RenderView;

typedef struct SpritePlacement
{
    SDL_FPoint world;
    SDL_FPoint origin;
    bool mirrored;
} SpritePlacement;

extern const SDL_Color player_colors[MAX_PLAYERS];
extern const SDL_Color color_white;

void draw_set_color(SDL_Renderer *renderer, SDL_Color color);
void draw_rect(SDL_Renderer *renderer, SDL_FRect rect, SDL_Color color);
void draw_text(SDL_Renderer *renderer, f32 x, f32 y, f32 scale, const char *text, SDL_Color color);
void draw_text_centered(SDL_Renderer *renderer, f32 center_x, f32 y, f32 scale, const char *text,
                        SDL_Color color);
f32 view_snap(const RenderView *view, f32 value);
SDL_FPoint view_from_world(const RenderView *view, f32 x, f32 y);
void draw_world_rect(const RenderView *view, SDL_FRect rect, SDL_Color color);
void draw_sprite(const RenderView *view, const ClipFrame *frame, SpritePlacement placement,
                 SDL_Color color);

void render_camera_reset(RenderContext *render);
void render_camera_update(RenderContext *render, const Game *game);

void render_backdrop(const RenderView *view, ArenaTheme theme);
void render_tiles(const RenderView *view, const Room *room);
void render_fighter(const RenderView *view, const Fighter *fighter, const Room *room,
                    SDL_Color color);
void render_fighter_bounds(const RenderView *view, const Fighter *fighter);
SpritePlacement fighter_placement(const FighterState *state, const FighterPose *pose);

void render_fighter_sword(const RenderView *view, const Fighter *fighter, const FighterPose *pose,
                          SpritePlacement body);
void render_sword_line(const RenderView *view, const Fighter *fighter, SDL_Color color);
f32 sword_recoil(const Fighter *fighter, const ClipFrame *frame, SpritePlacement body);
void render_loose_swords(const RenderView *view, const CombatState *combat, const Room *room);

void render_hud(SDL_Renderer *renderer, const Game *game);
void render_menu(SDL_Renderer *renderer, const MenuContext *menu);
void render_victory_screen(SDL_Renderer *renderer, const Game *game, i32 winner_index);

#endif
