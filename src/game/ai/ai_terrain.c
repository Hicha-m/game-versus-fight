#include "ai_internal.h"

#define BODY_ROWS 2
#define JUMP_ROWS 5
#define FEET_PROBE 1.0f
#define CLOUD_ALERT_TIME 0.20f

static i32 column_at(const Room *room, f32 x)
{
    i32 column = (i32)((x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
    if (column < 0)
        return 0;
    return column < room->width_tiles ? column : room->width_tiles - 1;
}

static bool tile_supports(const Room *room, i32 column, i32 row)
{
    TileType tile = room_get_tile(room, column, row);
    return tile == TILE_SOLID || tile == TILE_PLATFORM || tile == TILE_CLOUD;
}

static bool column_is_free(const Room *room, i32 column, i32 row, i32 rows)
{
    for (i32 above = 1; above <= rows; above++)
    {
        TileType tile = room_get_tile(room, column, row - above);
        if (tile == TILE_SOLID || tile == TILE_HAZARD)
            return false;
    }
    return true;
}

bool ai_can_stand(const Room *room, i32 column, i32 row)
{
    return column >= 0 && column < room->width_tiles && row >= BODY_ROWS &&
           row < room->height_tiles && tile_supports(room, column, row) &&
           column_is_free(room, column, row, BODY_ROWS);
}

i32 ai_feet_row(const FighterState *state)
{
    return (i32)((state->pos.y + PLAYER_HEIGHT + FEET_PROBE) / TILE_SIZE);
}

bool ai_ground_is_flat(const Room *room, const FighterState *state, i32 direction, f32 distance)
{
    i32 row = ai_feet_row(state);
    i32 last = column_at(room, state->pos.x + (f32)direction * distance);
    for (i32 column = column_at(room, state->pos.x);; column += direction)
    {
        if (!ai_can_stand(room, column, row))
            return false;
        if (column == last || direction == 0)
            return true;
    }
}

bool ai_has_jump_room(const Room *room, const FighterState *state, i32 direction, f32 distance)
{
    if (!ai_ground_is_flat(room, state, direction, distance))
        return false;
    i32 row = ai_feet_row(state);
    i32 last = column_at(room, state->pos.x + (f32)direction * distance);
    for (i32 column = column_at(room, state->pos.x); direction != 0; column += direction)
    {
        if (!column_is_free(room, column, row, JUMP_ROWS))
            return false;
        if (column == last)
            break;
    }
    return true;
}

bool ai_footing_is_failing(const Room *room, const FighterState *state)
{
    i32 column = column_at(room, state->pos.x);
    i32 row = ai_feet_row(state);
    return state->grounded && room_get_tile(room, column, row) == TILE_CLOUD &&
           room->cloud_wear[row][column] > CLOUD_ALERT_TIME;
}
