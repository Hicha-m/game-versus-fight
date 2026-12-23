#include <string.h>

#include "room_canvas.h"

#define EDGE_TRIGGER_MARGIN 12
#define FLOATING_ISLAND_THICKNESS 3
#define SPAWN_HALF_DISTANCE 5
#define SPAWN_BODY_ROWS 2

typedef struct SymbolTiles
{
    char symbol;
    TileType surface;
    TileType bottom;
} SymbolTiles;

static const SymbolTiles SYMBOL_TILES[] = {
    {SYMBOL_EMPTY, TILE_EMPTY, TILE_EMPTY},
    {SYMBOL_GROUND, TILE_SOLID, TILE_SOLID},
    {SYMBOL_PLATFORM, TILE_PLATFORM, TILE_EMPTY},
    {SYMBOL_CLOUD, TILE_CLOUD, TILE_EMPTY},
    {SYMBOL_SPIKE_PIT, TILE_EMPTY, TILE_HAZARD},
    {SYMBOL_BRIDGE_OVER_SPIKES, TILE_PLATFORM, TILE_HAZARD},
    {SYMBOL_CEILING, TILE_SOLID, TILE_EMPTY},
};

static SymbolTiles tiles_for_symbol(char symbol)
{
    i32 count = (i32)(sizeof(SYMBOL_TILES) / sizeof(SYMBOL_TILES[0]));
    for (i32 i = 0; i < count; i++)
        if (SYMBOL_TILES[i].symbol == symbol)
            return SYMBOL_TILES[i];
    return SYMBOL_TILES[0];
}

void room_clear(Room *room, ArenaTheme theme)
{
    memset(room, 0, sizeof(*room));
    room->theme = theme;
    room->height_tiles = ROOM_HEIGHT_TILES;
}

static void extend_ground_down(Room *room, i32 column, i32 surface_row)
{
    i32 last_row = ROOM_HEIGHT_TILES - 1;
    if (room->theme == ARENA_THEME_CLOUDS && surface_row + FLOATING_ISLAND_THICKNESS <= last_row)
        last_row = surface_row + FLOATING_ISLAND_THICKNESS - 1;
    for (i32 row = surface_row + 1; row <= last_row; row++)
        room->tiles[row][column] = TILE_SOLID;
}

static void extend_ceiling_up(Room *room, i32 column, i32 lowest_row)
{
    for (i32 row = 0; row < lowest_row; row++)
        room->tiles[row][column] = TILE_SOLID;
}

static void stamp_column(Room *room, const PieceShape *shape, i32 shape_column, i32 column,
                         i32 base_row)
{
    for (i32 shape_row = 0; shape_row < shape->height; shape_row++)
    {
        char symbol = shape->cells[shape_row][shape_column];
        i32 row = base_row - (shape->height - 1 - shape_row);
        room->tiles[row][column] = tiles_for_symbol(symbol).surface;
        if (symbol == SYMBOL_CEILING)
            extend_ceiling_up(room, column, row);
    }
    TileType bottom = tiles_for_symbol(shape->cells[shape->height - 1][shape_column]).bottom;
    if (bottom == TILE_SOLID)
        extend_ground_down(room, column, base_row);
    else
        room->tiles[ROOM_HEIGHT_TILES - 1][column] = bottom;
}

void room_stamp_shape(Room *room, const PieceShape *shape, i32 first_column, i32 base_level)
{
    for (i32 i = 0; i < shape->width; i++)
        stamp_column(room, shape, i, first_column + i, GROUND_BASE_ROW - base_level);
}

static bool is_open_above(const Room *room, i32 column, i32 surface_row)
{
    for (i32 row = surface_row - SPAWN_BODY_ROWS; row < surface_row; row++)
        if (room_get_tile(room, column, row) != TILE_EMPTY)
            return false;
    return true;
}

static i32 find_stable_ground(const Room *room, i32 column)
{
    for (i32 row = ROOM_HEIGHT_TILES - 1; row >= SPAWN_BODY_ROWS; row--)
        if (room_get_tile(room, column, row) == TILE_SOLID && is_open_above(room, column, row))
            return row;
    return -1;
}

static Vec2 spawn_beside_center(const Room *room, i32 first_column, i32 step)
{
    for (i32 column = first_column; column >= 0 && column < room->width_tiles; column += step)
    {
        i32 row = find_stable_ground(room, column);
        if (row >= 0)
            return (Vec2){column * TILE_SIZE + (TILE_SIZE - PLAYER_WIDTH) / 2,
                          row * TILE_SIZE - PLAYER_HEIGHT};
    }
    return (Vec2){0};
}

void room_finish(Room *room, i32 width_tiles, i32 duel_center)
{
    room->width_tiles = width_tiles;
    room->transition.left_trigger_x = EDGE_TRIGGER_MARGIN;
    room->transition.right_trigger_x = (f32)(width_tiles * TILE_SIZE - EDGE_TRIGGER_MARGIN);
    room->spawns.attacker_spawn = spawn_beside_center(room, duel_center - SPAWN_HALF_DISTANCE, -1);
    room->spawns.defender_spawn =
        spawn_beside_center(room, duel_center + SPAWN_HALF_DISTANCE - 1, 1);
}

void room_unfold_left_half(Room *room, i32 half_width)
{
    for (i32 row = 0; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < half_width; column++)
            room->tiles[row][2 * half_width - 1 - column] = room->tiles[row][column];
}

static Vec2 mirror_spawn(const Room *room, Vec2 spawn)
{
    return (Vec2){room->width_tiles * TILE_SIZE - PLAYER_WIDTH - spawn.x, spawn.y};
}

void room_copy_mirrored(const Room *source, Room *destination)
{
    room_clear(destination, source->theme);
    destination->width_tiles = source->width_tiles;
    destination->transition = source->transition;
    destination->spawns.attacker_spawn = mirror_spawn(source, source->spawns.defender_spawn);
    destination->spawns.defender_spawn = mirror_spawn(source, source->spawns.attacker_spawn);
    for (i32 row = 0; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < source->width_tiles; column++)
            destination->tiles[row][column] = source->tiles[row][source->width_tiles - 1 - column];
}
