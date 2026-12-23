#include "combat_internal.h"
#include "game/combat/terrain_checks.h"
#include "traversal_internal.h"
#include <math.h>

#define MAX_FLIGHT_TICKS 120
#define TAKEOFF_RADIUS 8
#define NO_SURFACE 0

typedef struct SurfaceMap
{
    const Room *room;
    i32 count;
    i32 labels[ROOM_HEIGHT_TILES][ROOM_MAX_WIDTH_TILES];
    bool reached[ROOM_HEIGHT_TILES * ROOM_MAX_WIDTH_TILES];
} SurfaceMap;

typedef struct JumpPlan
{
    i32 steering;
    i32 steering_delay;
} JumpPlan;

static const JumpPlan JUMP_PLANS[] = {{0, 0},  {1, 0},   {-1, 0}, {1, 10}, {-1, 10},
                                      {1, 18}, {-1, 18}, {1, 24}, {-1, 24}};

static bool is_surface(const Room *room, i32 column, i32 row)
{
    return tile_is_standable(room_get_tile(room, column, row)) &&
           room_get_tile(room, column, row - 1) != TILE_SOLID &&
           room_get_tile(room, column, row - 2) != TILE_SOLID;
}

static void label_surfaces(SurfaceMap *map)
{
    for (i32 row = 2; row < ROOM_HEIGHT_TILES; row++)
        for (i32 column = 0; column < map->room->width_tiles; column++)
        {
            if (!is_surface(map->room, column, row))
                continue;
            i32 previous = column > 0 ? map->labels[row][column - 1] : NO_SURFACE;
            map->labels[row][column] = previous != NO_SURFACE ? previous : ++map->count;
        }
}

static i32 surface_under(const SurfaceMap *map, const Fighter *fighter)
{
    i32 row = (i32)floorf((fighter->state.pos.y + PLAYER_HEIGHT + 1) / TILE_SIZE);
    i32 left = (i32)floorf(fighter->state.pos.x / TILE_SIZE);
    i32 right = (i32)floorf((fighter->state.pos.x + PLAYER_WIDTH - 1) / TILE_SIZE);
    if (row < 0 || row >= ROOM_HEIGHT_TILES || left < 0 || right >= map->room->width_tiles)
        return NO_SURFACE;
    return map->labels[row][left] != NO_SURFACE ? map->labels[row][left] : map->labels[row][right];
}

static i32 landing_surface(const SurfaceMap *map, i32 column, i32 row, JumpPlan plan)
{
    Vec2 start = {column * TILE_SIZE + (TILE_SIZE - PLAYER_WIDTH) / 2,
                  row * TILE_SIZE - PLAYER_HEIGHT};
    Fighter jumper = probe_fighter_at(start, true);
    for (i32 tick = 0; tick < MAX_FLIGHT_TICKS; tick++)
    {
        i32 steering = tick >= plan.steering_delay ? plan.steering : 0;
        PlayerCommand command = {
            .right_pressed = steering > 0, .left_pressed = steering < 0, .jump_pressed = tick == 0};
        if (!probe_fighter_step(&jumper, map->room, &command))
            return NO_SURFACE;
        if (jumper.state.grounded)
            return surface_under(map, &jumper);
    }
    return NO_SURFACE;
}

static bool jumps_reach_surface(const SurfaceMap *map, i32 column, i32 row, i32 target)
{
    i32 plan_count = (i32)(sizeof(JUMP_PLANS) / sizeof(JUMP_PLANS[0]));
    for (i32 i = 0; i < plan_count; i++)
        if (landing_surface(map, column, row, JUMP_PLANS[i]) == target)
            return true;
    return false;
}

static bool is_reached(const SurfaceMap *map, i32 column, i32 row)
{
    return column >= 0 && column < map->room->width_tiles &&
           map->labels[row][column] != NO_SURFACE && map->reached[map->labels[row][column]];
}

static bool reachable_near_tile(const SurfaceMap *map, i32 column, i32 row)
{
    i32 target = map->labels[row][column];
    for (i32 offset = 0; offset <= TAKEOFF_RADIUS; offset++)
        for (i32 side = -1; side <= 1; side += 2)
            for (i32 takeoff_row = ROOM_HEIGHT_TILES - 1; takeoff_row >= 2; takeoff_row--)
                if (is_reached(map, column + side * offset, takeoff_row) &&
                    jumps_reach_surface(map, column + side * offset, takeoff_row, target))
                    return true;
    return false;
}

static bool reach_more_surfaces(SurfaceMap *map)
{
    bool progress = false;
    for (i32 row = ROOM_HEIGHT_TILES - 1; row >= 2; row--)
        for (i32 column = 0; column < map->room->width_tiles; column++)
        {
            i32 label = map->labels[row][column];
            if (label == NO_SURFACE || map->reached[label] ||
                !reachable_near_tile(map, column, row))
                continue;
            map->reached[label] = true;
            progress = true;
        }
    return progress;
}

bool combat_room_surfaces_reachable(const Room *room)
{
    Vec2 entrance;
    if (!room || !combat_safe_spawn(room, 0, &entrance))
        return false;
    SurfaceMap map = {.room = room};
    label_surfaces(&map);
    Fighter visitor = probe_fighter_at(entrance, true);
    map.reached[surface_under(&map, &visitor)] = true;
    while (reach_more_surfaces(&map))
        continue;
    for (i32 label = 1; label <= map.count; label++)
        if (!map.reached[label])
            return false;
    return true;
}
