#include "render_internal.h"

#include <math.h>

#define VIEW_WIDTH (WINDOW_WIDTH / 2.0f)
#define VIEW_HEIGHT (WINDOW_HEIGHT / 2.0f)
#define HORIZON_Y 296.0f

typedef struct ScrollLayer
{
    f32 parallax;
    f32 spacing;
    f32 start;
} ScrollLayer;

typedef struct Prop
{
    AssetTextureId texture;
    SDL_FRect source;
    SDL_Color tint;
    f32 stretched_height;
} Prop;

static f32 layer_origin(const RenderView *view, const ScrollLayer *layer)
{
    f32 scroll = fmodf(view->camera.position.x * layer->parallax, layer->spacing);
    return view_snap(view, layer->start - layer->spacing - scroll);
}

static i32 layer_index_offset(const RenderView *view, const ScrollLayer *layer)
{
    return (i32)floorf(view->camera.position.x * layer->parallax / layer->spacing);
}

static void draw_prop(const RenderView *view, const Prop *prop, f32 x, f32 y)
{
    SDL_Texture *texture = assets_get_texture(prop->texture);
    if (!texture)
        return;
    f32 height =
        prop->stretched_height > 0 ? prop->stretched_height : prop->source.h * SPRITE_PIXEL_SIZE;
    SDL_FRect target = {view_snap(view, x), view_snap(view, y), prop->source.w * SPRITE_PIXEL_SIZE,
                        height};
    SDL_SetTextureColorMod(texture, prop->tint.r, prop->tint.g, prop->tint.b);
    SDL_RenderTexture(view->renderer, texture, &prop->source, &target);
}

static void draw_prop_layer(const RenderView *view, const Prop *prop, ScrollLayer layer, f32 y)
{
    for (f32 x = layer_origin(view, &layer); x < VIEW_WIDTH; x += layer.spacing)
        draw_prop(view, prop, x, y);
}

static void draw_band_layer(const RenderView *view, SDL_FRect band, SDL_Color color,
                            ScrollLayer layer)
{
    for (f32 x = layer_origin(view, &layer); x < VIEW_WIDTH; x += layer.spacing)
        draw_rect(view->renderer, (SDL_FRect){x + band.x, band.y, band.w, band.h}, color);
}

static void fill_backdrop(const RenderView *view, SDL_Color color)
{
    draw_rect(view->renderer, (SDL_FRect){0, 0, VIEW_WIDTH, VIEW_HEIGHT}, color);
}

static void draw_castle(const RenderView *view)
{
    const SDL_Color stone = {150, 96, 78, 255};
    const Prop window = {ASSET_TEX_WINDOW, {0, 0, 32, 48}, {120, 110, 100, 255}, 0};
    const Prop candle = {ASSET_TEX_CANDLE, {0, 0, 9, 12}, {255, 200, 120, 255}, 0};
    const Prop capital = {ASSET_TEX_PILLAR, {0, 0, 32, 10}, stone, 0};
    const Prop shaft = {ASSET_TEX_PILLAR, {0, 40, 32, 1}, stone, HORIZON_Y - 45};
    const Prop base = {ASSET_TEX_PILLAR, {0, 86, 32, 10}, stone, 0};
    const ScrollLayer walls = {0.15f, 128, 40};
    const ScrollLayer pillars = {0.3f, 128, 0};

    fill_backdrop(view, (SDL_Color){62, 27, 25, 255});
    for (f32 y = 24; y < HORIZON_Y; y += 24)
        draw_rect(view->renderer, (SDL_FRect){0, y, VIEW_WIDTH, 1.5f},
                  (SDL_Color){54, 22, 22, 255});
    draw_prop_layer(view, &window, walls, 84);
    draw_prop_layer(view, &candle, (ScrollLayer){0.15f, 128, 57}, 184);
    draw_prop_layer(view, &shaft, pillars, 30);
    draw_prop_layer(view, &capital, pillars, 15);
    draw_prop_layer(view, &base, pillars, HORIZON_Y - 15);
}

static void draw_wilds(const RenderView *view)
{
    const Prop far_tree = {ASSET_TEX_TREE, {0, 0, 196, 173}, {150, 120, 150, 255}, 0};
    const Prop near_trunk = {ASSET_TEX_TRUNK, {0, 0, 128, 200}, {200, 150, 160, 255}, 0};
    const Prop leaves = {ASSET_TEX_LEAVES, {0, 0, 320, 100}, {170, 150, 160, 255}, 0};

    fill_backdrop(view, (SDL_Color){88, 40, 62, 255});
    draw_rect(view->renderer, (SDL_FRect){0, 190, VIEW_WIDTH, 120}, (SDL_Color){74, 31, 52, 255});
    draw_prop_layer(view, &far_tree, (ScrollLayer){0.15f, 330, 60}, HORIZON_Y - 256);
    draw_prop_layer(view, &near_trunk, (ScrollLayer){0.3f, 270, 0}, HORIZON_Y - 298);
    draw_prop_layer(view, &leaves, (ScrollLayer){0.4f, 480, 0}, -48);
}

static void draw_mines(const RenderView *view)
{
    const Prop rock = {ASSET_TEX_DIRT, {0, 0, 320, 200}, {255, 255, 255, 255}, 0};
    const Prop boulder = {ASSET_TEX_BOULDERS, {0, 0, 64, 64}, {130, 130, 150, 255}, 0};
    const SDL_Color timber = {72, 52, 44, 255};
    const SDL_Color timber_light = {92, 68, 54, 255};
    const ScrollLayer frames = {0.3f, 180, 0};

    fill_backdrop(view, (SDL_Color){26, 20, 17, 255});
    draw_prop_layer(view, &rock, (ScrollLayer){0.1f, 480, 0}, 0);
    draw_prop_layer(view, &rock, (ScrollLayer){0.1f, 480, 0}, 300);
    draw_prop_layer(view, &boulder, (ScrollLayer){0.2f, 210, 90}, HORIZON_Y - 80);
    draw_band_layer(view, (SDL_FRect){30, 60, 12, 236}, timber, frames);
    draw_band_layer(view, (SDL_FRect){30, 60, 3, 236}, timber_light, frames);
    draw_band_layer(view, (SDL_FRect){0, 48, 180, 12}, timber, frames);
    draw_band_layer(view, (SDL_FRect){0, 48, 180, 3}, timber_light, frames);
    draw_band_layer(view, (SDL_FRect){87, 60, 1.5f, 18}, timber_light, frames);
    draw_band_layer(view, (SDL_FRect){84, 78, 7.5f, 9}, (SDL_Color){226, 150, 66, 255}, frames);
    draw_band_layer(view, (SDL_FRect){78, 87, 19.5f, 1.5f}, timber_light, frames);
}

static void draw_clouds(const RenderView *view)
{
    const f32 heights[] = {30, 130, 70, 175};
    const Prop cloud = {ASSET_TEX_CLOUD, {0, 0, 92, 83}, {150, 172, 214, 255}, 0};
    const ScrollLayer layer = {0.15f, 170, 0};
    i32 index = layer_index_offset(view, &layer);

    fill_backdrop(view, (SDL_Color){70, 96, 152, 255});
    draw_rect(view->renderer, (SDL_FRect){0, 0, VIEW_WIDTH, 90}, (SDL_Color){58, 80, 134, 255});
    draw_rect(view->renderer, (SDL_FRect){0, 240, VIEW_WIDTH, 120}, (SDL_Color){88, 116, 172, 255});
    for (f32 x = layer_origin(view, &layer); x < VIEW_WIDTH; x += layer.spacing)
        draw_prop(view, &cloud, x, heights[index++ & 3]);
}

void render_backdrop(const RenderView *view, ArenaTheme theme)
{
    static void (*const painters[])(const RenderView *) = {
        [ARENA_THEME_CASTLE] = draw_castle,
        [ARENA_THEME_WILDS] = draw_wilds,
        [ARENA_THEME_MINES] = draw_mines,
        [ARENA_THEME_CLOUDS] = draw_clouds,
    };
    if ((size_t)theme < SDL_arraysize(painters))
        painters[theme](view);
}
