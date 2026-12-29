#include "render_internal.h"

#include <math.h>

#define PLATFORM_THICKNESS 10.0f
#define EDGE_THICKNESS 3.0f
#define SPIKE_WIDTH 8.0f
#define CLOUD_RETURN_NOTICE 1.0f
#define RETURNING_PUFF_WIDTH 8.0f

typedef struct TilePalette
{
    SDL_Color base;
    SDL_Color light;
    SDL_Color shade;
} TilePalette;

typedef struct TileCell
{
    const Room *room;
    i32 column;
    i32 row;
    f32 x;
    f32 y;
} TileCell;

static const TilePalette palettes[] = {
    [ARENA_THEME_CASTLE] = {{176, 122, 60, 255}, {226, 176, 88, 255}, {142, 94, 48, 255}},
    [ARENA_THEME_WILDS] = {{104, 98, 30, 255}, {158, 156, 40, 255}, {82, 74, 26, 255}},
    [ARENA_THEME_MINES] = {{92, 76, 64, 255}, {136, 114, 92, 255}, {70, 57, 49, 255}},
    [ARENA_THEME_CLOUDS] = {{206, 210, 226, 255}, {244, 246, 252, 255}, {180, 188, 212, 255}},
};
static const SDL_Color hazard_base = {110, 26, 36, 255};
static const SDL_Color hazard_spike = {214, 214, 220, 255};

static bool has_neighbor(const TileCell *cell, i32 dx, i32 dy)
{
    TileType own = room_get_tile(cell->room, cell->column, cell->row);
    return room_get_tile(cell->room, cell->column + dx, cell->row + dy) == own;
}

static void draw_cell_rect(const RenderView *view, const TileCell *cell, SDL_FRect local,
                           SDL_Color color)
{
    local.x += cell->x;
    local.y += cell->y;
    draw_world_rect(view, local, color);
}

static void draw_masonry(const RenderView *view, const TileCell *cell, const TilePalette *palette)
{
    f32 joint = (cell->row & 1) ? 8.0f : 24.0f;
    draw_cell_rect(view, cell, (SDL_FRect){0, 15, TILE_SIZE, 1.5f}, palette->shade);
    draw_cell_rect(view, cell, (SDL_FRect){0, 30.5f, TILE_SIZE, 1.5f}, palette->shade);
    draw_cell_rect(view, cell, (SDL_FRect){joint, 0, 1.5f, 15}, palette->shade);
    draw_cell_rect(view, cell, (SDL_FRect){TILE_SIZE - joint, 16.5f, 1.5f, 14}, palette->shade);
}

static void draw_speckles(const RenderView *view, const TileCell *cell, const TilePalette *palette)
{
    i32 seed = cell->column * 7 + cell->row * 13;
    for (i32 i = 0; i < 3; i++)
    {
        f32 x = (f32)((seed + i * 11) % 9) * 3;
        f32 y = 6 + (f32)((seed * 3 + i * 5) % 8) * 3;
        draw_cell_rect(view, cell, (SDL_FRect){x, y, i == 0 ? 6 : 3, 1.5f}, palette->shade);
    }
}

static void draw_grass(const RenderView *view, const TileCell *cell, const TilePalette *palette)
{
    for (i32 blade = 0; blade < 8; blade++)
    {
        f32 height = 3 + (f32)((cell->column * 5 + blade * 3) % 4) * 1.5f;
        draw_cell_rect(view, cell, (SDL_FRect){(f32)blade * 4, -height, 1.5f, height},
                       palette->light);
    }
}

static void draw_solid(const RenderView *view, const TileCell *cell, ArenaTheme theme)
{
    const TilePalette *palette = &palettes[theme];
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, TILE_SIZE}, palette->base);
    if (theme == ARENA_THEME_CASTLE)
        draw_masonry(view, cell, palette);
    else
        draw_speckles(view, cell, palette);
    if (!has_neighbor(cell, -1, 0) && cell->column > 0)
        draw_cell_rect(view, cell, (SDL_FRect){0, 0, 1.5f, TILE_SIZE}, palette->shade);
    if (!has_neighbor(cell, 1, 0) && cell->column < cell->room->width_tiles - 1)
        draw_cell_rect(view, cell, (SDL_FRect){TILE_SIZE - 1.5f, 0, 1.5f, TILE_SIZE},
                       palette->shade);
    if (has_neighbor(cell, 0, -1))
        return;
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, EDGE_THICKNESS}, palette->light);
    if (theme == ARENA_THEME_WILDS)
        draw_grass(view, cell, palette);
}

static void draw_platform(const RenderView *view, const TileCell *cell, ArenaTheme theme)
{
    const TilePalette *palette = &palettes[theme];
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, PLATFORM_THICKNESS}, palette->base);
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, EDGE_THICKNESS}, palette->light);
    draw_cell_rect(view, cell, (SDL_FRect){0, PLATFORM_THICKNESS - 1.5f, TILE_SIZE, 1.5f},
                   palette->shade);
    if (!has_neighbor(cell, -1, 0))
        draw_cell_rect(view, cell, (SDL_FRect){3, PLATFORM_THICKNESS, 4.5f, 6}, palette->shade);
    if (!has_neighbor(cell, 1, 0))
        draw_cell_rect(view, cell, (SDL_FRect){TILE_SIZE - 7.5f, PLATFORM_THICKNESS, 4.5f, 6},
                       palette->shade);
}

static void draw_hazard(const RenderView *view, const TileCell *cell)
{
    if (has_neighbor(cell, 0, -1))
    {
        draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, TILE_SIZE}, hazard_base);
        return;
    }
    draw_cell_rect(view, cell, (SDL_FRect){0, 20, TILE_SIZE, TILE_SIZE - 20}, hazard_base);
    for (f32 x = 0; x < TILE_SIZE; x += SPIKE_WIDTH)
        for (i32 step = 0; step < 3; step++)
            draw_cell_rect(view, cell,
                           (SDL_FRect){x + 3 - step * 1.5f, 2 + step * 6.0f, 2 + step * 3.0f, 6},
                           hazard_spike);
}

static void draw_cloud(const RenderView *view, const TileCell *cell)
{
    f32 wear = cell->room->cloud_wear[cell->row][cell->column];
    f32 worn = SDL_clamp(wear / CLOUD_SUPPORT_DURATION, 0.0f, 1.0f);
    const TilePalette *palette = &palettes[ARENA_THEME_CLOUDS];
    f32 thickness = roundf((TILE_SIZE - 8) * (1 - worn * 0.7f));
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, thickness}, palette->base);
    draw_cell_rect(view, cell, (SDL_FRect){0, 0, TILE_SIZE, EDGE_THICKNESS}, palette->light);
    draw_cell_rect(view, cell, (SDL_FRect){4, thickness, 12, 4}, palette->base);
    draw_cell_rect(view, cell, (SDL_FRect){20, thickness, 9, 3}, palette->shade);
}

static void draw_returning_cloud(const RenderView *view, const TileCell *cell)
{
    f32 wear = cell->room->cloud_wear[cell->row][cell->column];
    if (wear >= 0 || wear < -CLOUD_RETURN_NOTICE)
        return;
    f32 width = RETURNING_PUFF_WIDTH + (TILE_SIZE - RETURNING_PUFF_WIDTH) * (1 + wear);
    draw_cell_rect(view, cell,
                   (SDL_FRect){roundf((TILE_SIZE - width) / 2), 0, roundf(width), EDGE_THICKNESS},
                   palettes[ARENA_THEME_CLOUDS].shade);
}

static void draw_tile(const RenderView *view, const TileCell *cell)
{
    ArenaTheme theme = cell->room->theme;
    switch (room_get_tile(cell->room, cell->column, cell->row))
    {
    case TILE_SOLID:
        draw_solid(view, cell, theme);
        break;
    case TILE_PLATFORM:
        draw_platform(view, cell, theme);
        break;
    case TILE_HAZARD:
        draw_hazard(view, cell);
        break;
    case TILE_CLOUD:
        draw_cloud(view, cell);
        break;
    case TILE_EMPTY:
        draw_returning_cloud(view, cell);
        break;
    default:
        break;
    }
}

void render_tiles(const RenderView *view, const Room *room)
{
    f32 view_width = WINDOW_WIDTH / view->camera.zoom;
    i32 first = SDL_max(0, (i32)(view->camera.position.x / TILE_SIZE));
    i32 last = SDL_min(room->width_tiles - 1,
                       (i32)((view->camera.position.x + view_width) / TILE_SIZE) + 1);
    for (i32 row = 0; row < room->height_tiles; row++)
        for (i32 column = first; column <= last; column++)
        {
            TileCell cell = {room, column, row, (f32)(column * TILE_SIZE), (f32)(row * TILE_SIZE)};
            draw_tile(view, &cell);
        }
}
