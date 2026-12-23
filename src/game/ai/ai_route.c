#include <float.h>
#include <stdlib.h>

#include "ai_internal.h"

#define MAX_SURFACES 192
#define MAX_JUMP_RISE 3
#define MAX_RISING_GAP 3
#define MAX_LEVEL_GAP 5
#define CLIMB_COST 1.5f
#define DROP_COST 0.4f
#define STANDING_INSET 4.0f
#define NO_SURFACE (-1)

typedef struct Surface
{
    i32 row;
    i32 first;
    i32 last;
} Surface;

typedef struct SurfaceMap
{
    Surface surfaces[MAX_SURFACES];
    i32 count;
} SurfaceMap;

typedef struct Leg
{
    const Room *room;
    const Surface *from;
    const Surface *to;
    i32 arrival;
    i32 goal_column;
} Leg;

typedef struct Link
{
    i32 entry;
    f32 cost;
} Link;

static const Link NO_LINK = {0, FLT_MAX};

typedef struct Search
{
    f32 cost[MAX_SURFACES];
    i32 arrival[MAX_SURFACES];
    i32 parent[MAX_SURFACES];
    bool closed[MAX_SURFACES];
} Search;

static i32 clamp_column(i32 column, i32 low, i32 high)
{
    if (column < low)
        return low;
    return column > high ? high : column;
}

static i32 column_of(f32 x)
{
    return (i32)((x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
}

static void map_surfaces(const Room *room, SurfaceMap *map)
{
    map->count = 0;
    for (i32 row = room->height_tiles - 1; row >= 2; row--)
        for (i32 column = 0; column < room->width_tiles; column++)
        {
            if (!ai_can_stand(room, column, row))
                continue;
            i32 first = column;
            while (column + 1 < room->width_tiles && ai_can_stand(room, column + 1, row))
                column++;
            if (map->count < MAX_SURFACES)
                map->surfaces[map->count++] = (Surface){row, first, column};
        }
}

static i32 surface_at(const SurfaceMap *map, i32 column, i32 row)
{
    for (i32 i = 0; i < map->count; i++)
    {
        const Surface *surface = &map->surfaces[i];
        if (surface->row == row && column >= surface->first && column <= surface->last)
            return i;
    }
    return NO_SURFACE;
}

static i32 surface_near(const Room *room, const SurfaceMap *map, Vec2 position)
{
    i32 row = (i32)((position.y + PLAYER_HEIGHT + 1.0f) / TILE_SIZE);
    i32 center = clamp_column(column_of(position.x), 0, room->width_tiles - 1);
    for (i32 offset = 0; offset <= 2 * MAX_LEVEL_GAP; offset++)
    {
        i32 column = center + ((offset % 2) ? (offset + 1) / 2 : -offset / 2);
        for (i32 below = row; below < room->height_tiles; below++)
        {
            i32 found = surface_at(map, column, below);
            if (found != NO_SURFACE)
                return found;
        }
        for (i32 above = row - 1; above >= 2; above--)
        {
            i32 found = surface_at(map, column, above);
            if (found != NO_SURFACE)
                return found;
        }
    }
    return NO_SURFACE;
}

static bool wall_is_continuous(const Room *room, i32 column, i32 top_row, i32 bottom_row)
{
    for (i32 row = top_row; row < bottom_row; row++)
        if (room_get_tile(room, column, row) != TILE_SOLID)
            return false;
    return true;
}

static bool drop_is_clear(const Leg *leg, i32 column)
{
    for (i32 row = leg->from->row - 1; row < leg->to->row; row++)
        if (room_get_tile(leg->room, column, row) == TILE_SOLID)
            return false;
    return true;
}

static bool can_hop(const Leg *leg, i32 entry, i32 gap)
{
    i32 rise = leg->from->row - leg->to->row;
    if (rise <= 0)
        return gap <= MAX_LEVEL_GAP;
    if (rise <= MAX_JUMP_RISE)
        return gap <= MAX_RISING_GAP;
    return gap == 0 && wall_is_continuous(leg->room, entry, leg->to->row, leg->from->row);
}

static Link make_link(const Leg *leg, i32 takeoff, i32 entry)
{
    i32 rise = leg->from->row - leg->to->row;
    i32 progress = abs(leg->arrival - leg->goal_column) - abs(entry - leg->goal_column);
    f32 height_cost = rise > 0 ? (f32)rise * CLIMB_COST : (f32)-rise * DROP_COST;
    i32 run = abs(leg->arrival - takeoff) + abs(entry - takeoff);
    return (Link){entry, (f32)(run - progress) + height_cost};
}

static void keep_cheapest(Link *best, Link candidate)
{
    if (candidate.cost < best->cost)
        *best = candidate;
}

static Link link_separate(const Leg *leg)
{
    bool to_the_right = leg->to->first > leg->from->last;
    i32 takeoff = to_the_right ? leg->from->last : leg->from->first;
    i32 entry = to_the_right ? leg->to->first : leg->to->last;
    if (!can_hop(leg, entry, abs(entry - takeoff) - 1))
        return NO_LINK;
    return make_link(leg, takeoff, entry);
}

static Link link_down(const Leg *leg)
{
    const Surface *from = leg->from;
    Link best = NO_LINK;
    if (from->first > leg->to->first && drop_is_clear(leg, from->first - 1))
        keep_cheapest(&best, make_link(leg, from->first, from->first - 1));
    if (from->last < leg->to->last && drop_is_clear(leg, from->last + 1))
        keep_cheapest(&best, make_link(leg, from->last, from->last + 1));
    return best;
}

static Link link_up(const Leg *leg)
{
    const Surface *from = leg->from;
    const Surface *to = leg->to;
    Link best = NO_LINK;
    i32 above =
        clamp_column(clamp_column(leg->arrival, to->first, to->last), from->first, from->last);
    bool passes_through = room_get_tile(leg->room, above, to->row) != TILE_SOLID;
    if (passes_through && from->row - to->row <= MAX_JUMP_RISE)
        return make_link(leg, above, above);
    if (from->first < to->first && can_hop(leg, to->first, 0))
        keep_cheapest(&best, make_link(leg, to->first - 1, to->first));
    if (from->last > to->last && can_hop(leg, to->last, 0))
        keep_cheapest(&best, make_link(leg, to->last + 1, to->last));
    return best;
}

static Link link_surfaces(const Leg *leg)
{
    if (leg->to->first > leg->from->last || leg->to->last < leg->from->first)
        return link_separate(leg);
    return leg->to->row > leg->from->row ? link_down(leg) : link_up(leg);
}

static i32 pop_cheapest(const SurfaceMap *map, Search *search)
{
    i32 best = NO_SURFACE;
    for (i32 i = 0; i < map->count; i++)
        if (!search->closed[i] && search->cost[i] < FLT_MAX &&
            (best == NO_SURFACE || search->cost[i] < search->cost[best]))
            best = i;
    if (best != NO_SURFACE)
        search->closed[best] = true;
    return best;
}

static void search_init(const SurfaceMap *map, Search *search, i32 start, i32 start_column)
{
    for (i32 i = 0; i < map->count; i++)
    {
        search->cost[i] = FLT_MAX;
        search->closed[i] = false;
        search->parent[i] = NO_SURFACE;
    }
    search->cost[start] = 0;
    search->arrival[start] = start_column;
}

static void relax_neighbours(const Room *room, const SurfaceMap *map, Search *search, i32 current,
                             i32 goal_column)
{
    for (i32 next = 0; next < map->count; next++)
    {
        if (search->closed[next])
            continue;
        Leg leg = {room, &map->surfaces[current], &map->surfaces[next], search->arrival[current],
                   goal_column};
        Link link = link_surfaces(&leg);
        if (link.cost == FLT_MAX || search->cost[current] + link.cost >= search->cost[next])
            continue;
        search->cost[next] = search->cost[current] + link.cost;
        search->arrival[next] = link.entry;
        search->parent[next] = current;
    }
}

static bool search_route(const Room *room, const SurfaceMap *map, Search *search, i32 target,
                         i32 goal_column)
{
    i32 current;
    while ((current = pop_cheapest(map, search)) != NO_SURFACE)
    {
        if (current == target)
            return true;
        relax_neighbours(room, map, search, current, goal_column);
    }
    return false;
}

static AIWaypoint waypoint_on(const Surface *surface, f32 x, bool is_goal)
{
    return (AIWaypoint){true, is_goal, x, surface->row, surface->first, surface->last};
}

AIWaypoint ai_find_waypoint(const Room *room, const FighterState *from, Vec2 goal)
{
    SurfaceMap map;
    Search search;
    map_surfaces(room, &map);
    i32 start = surface_near(room, &map, from->pos);
    i32 target = surface_near(room, &map, goal);
    if (start == NO_SURFACE || target == NO_SURFACE)
        return (AIWaypoint){0};
    if (start == target)
        return waypoint_on(&map.surfaces[target], goal.x, true);

    search_init(&map, &search, start, column_of(from->pos.x));
    if (!search_route(room, &map, &search, target, column_of(goal.x)))
        return (AIWaypoint){0};
    i32 next = target;
    while (search.parent[next] != start)
        next = search.parent[next];
    return waypoint_on(&map.surfaces[next],
                       (f32)(search.arrival[next] * TILE_SIZE) + STANDING_INSET, false);
}
