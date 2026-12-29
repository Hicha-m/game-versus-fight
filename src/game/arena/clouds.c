#include <math.h>

#include "game/arena/arena.h"

static void collapse_cloud(Room *room, i32 column, i32 row)
{
    room->tiles[row][column] = TILE_EMPTY;
    room->cloud_wear[row][column] = -CLOUD_REGROWTH_DURATION;
}

void room_wear_cloud(Room *room, i32 column, i32 row, f32 dt)
{
    if (room_get_tile(room, column, row) != TILE_CLOUD)
        return;
    room->cloud_wear[row][column] += (1.0f + CLOUD_RECOVERY_SPEED) * dt;
    if (room->cloud_wear[row][column] > CLOUD_SUPPORT_DURATION)
        collapse_cloud(room, column, row);
}

static void recover_cloud(Room *room, i32 column, i32 row, f32 dt)
{
    f32 *wear = &room->cloud_wear[row][column];
    if (*wear > 0)
        *wear = fmaxf(0, *wear - CLOUD_RECOVERY_SPEED * dt);
    if (*wear >= 0)
        return;
    *wear = fminf(0, *wear + dt);
    if (*wear == 0)
        room->tiles[row][column] = TILE_CLOUD;
}

void room_recover_clouds(Room *room, f32 dt)
{
    for (i32 row = 0; row < room->height_tiles; row++)
        for (i32 column = 0; column < room->width_tiles; column++)
            recover_cloud(room, column, row, dt);
}
