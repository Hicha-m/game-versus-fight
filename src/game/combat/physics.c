#include <math.h>

#include "combat_internal.h"
#include "utils/utils.h"

#define SWEEP_STEP 4.0f
#define EDGE_EPSILON 0.01f
#define MAX_RISE_SPEED 10000.0f
#define WALL_CLIMB_SPEED -140.0f
#define WALL_SLIDE_SPEED 120.0f

typedef struct BodySweep
{
    Vec2 pos;
    Vec2 step;
    f32 body_offset;
    f32 body_height;
    i32 step_count;
    bool grounded;
} BodySweep;

static i32 tile_at(f32 position)
{
    return (i32)floorf(position / TILE_SIZE);
}

static bool body_overlaps_tile(const Room *room, f32 x, f32 y, f32 height, TileType tile)
{
    i32 last_column = tile_at(x + PLAYER_WIDTH - EDGE_EPSILON);
    i32 last_row = tile_at(y + height - EDGE_EPSILON);
    for (i32 row = tile_at(y); row <= last_row; row++)
        for (i32 column = tile_at(x); column <= last_column; column++)
            if (room_get_tile(room, column, row) == tile)
                return true;
    return false;
}

bool room_body_hits_shape(const Room *room, f32 x, f32 y, f32 height)
{
    return body_overlaps_tile(room, x, y, height, TILE_SOLID);
}

bool room_body_hits(const Room *room, f32 x, f32 y)
{
    return room_body_hits_shape(room, x, y, PLAYER_HEIGHT);
}

void fighter_apply_gravity(Fighter *fighter, f32 dt)
{
    FighterState *state = &fighter->state;
    if (state->grounded)
        return;
    state->vel.y = clampf(state->vel.y + fighter->stats.gravity * dt, -MAX_RISE_SPEED,
                          fighter->stats.max_fall_speed);
    if (state->alive && !state->is_attacking && !state->is_stunned && state->action_duration <= 0)
        state->action = state->vel.y < 0 ? FIGHTER_ACTION_JUMP : FIGHTER_ACTION_FALL;
}

void fighter_integrate_velocity(Fighter *fighter, f32 dt)
{
    fighter->state.pos.x += fighter->state.vel.x * dt;
    fighter->state.pos.y += fighter->state.vel.y * dt;
}

static bool supports_feet(TileType tile)
{
    return tile == TILE_SOLID || tile == TILE_PLATFORM || tile == TILE_CLOUD;
}

bool room_find_landing(const Room *room, f32 x, f32 from_y, f32 to_y, f32 *landing_y)
{
    i32 row = tile_at(to_y + PLAYER_HEIGHT + EDGE_EPSILON);
    f32 surface = (f32)(row * TILE_SIZE);
    if (from_y + PLAYER_HEIGHT > surface + EDGE_EPSILON || to_y + PLAYER_HEIGHT < surface)
        return false;
    i32 last_column = tile_at(x + PLAYER_WIDTH - EDGE_EPSILON);
    for (i32 column = tile_at(x); column <= last_column; column++)
        if (supports_feet(room_get_tile(room, column, row)))
        {
            *landing_y = surface - PLAYER_HEIGHT;
            return true;
        }
    return false;
}

static void sweep_horizontally(BodySweep *sweep, FighterState *state, const Room *room)
{
    f32 next_x = sweep->pos.x + sweep->step.x;
    if (!room_body_hits_shape(room, next_x, sweep->pos.y + sweep->body_offset, sweep->body_height))
    {
        sweep->pos.x = next_x;
        return;
    }
    state->wall_direction = sweep->step.x > 0 ? 1 : -1;
    state->vel.x = 0;
    sweep->step.x = 0;
}

static void sweep_vertically(BodySweep *sweep, FighterState *state, const Room *room)
{
    f32 next_y = sweep->pos.y + sweep->step.y;
    bool falling = sweep->step.y >= 0;
    bool landed = falling && room_find_landing(room, sweep->pos.x, sweep->pos.y, next_y, &next_y);
    bool blocked = !landed && room_body_hits_shape(room, sweep->pos.x, next_y + sweep->body_offset,
                                                   sweep->body_height);
    if (!blocked)
        sweep->pos.y = next_y;
    if (!landed && !blocked)
        return;
    sweep->grounded = sweep->grounded || falling;
    sweep->step.y = 0;
    state->vel.y = 0;
}

static BodySweep begin_sweep(Fighter *fighter, const Room *room, f32 dt)
{
    FighterState *state = &fighter->state;
    f32 dx = state->vel.x * dt, dy = state->vel.y * dt;
    Vec2 start = {state->pos.x - dx, state->pos.y - dy};
    bool under_low_ceiling =
        room_body_hits(room, start.x, start.y) &&
        !room_body_hits_shape(room, start.x, start.y + PLAYER_HEIGHT / 2, PLAYER_HEIGHT / 2);
    if (under_low_ceiling)
        state->crouching = true;

    f32 offset = fighter_get_body_rect(fighter).y - state->pos.y;
    i32 steps = (i32)fmaxf(1, ceilf(fmaxf(fabsf(dx), fabsf(dy)) / SWEEP_STEP));
    return (BodySweep){.pos = start,
                       .step = {dx / steps, dy / steps},
                       .body_offset = offset,
                       .body_height = PLAYER_HEIGHT - offset,
                       .step_count = steps};
}

static void apply_surface_contact(FighterState *state)
{
    if (!state->alive)
        return;
    if (state->grounded)
        state->coyote_time = DEFAULT_COYOTE_TIME;
    else if (state->wall_direction && state->wall_jump_lock <= 0)
        state->vel.y = state->climbing ? WALL_CLIMB_SPEED : fminf(state->vel.y, WALL_SLIDE_SPEED);
}

static void stop_on_hazard(FighterState *state)
{
    state->alive = false;
    state->action = FIGHTER_ACTION_DEAD;
    state->vel = (Vec2){0, 0};
    state->grounded = true;
}

void fighter_resolve_world_collision(Fighter *fighter, const Room *room, f32 dt)
{
    FighterState *state = &fighter->state;
    if (dt <= 0)
        return;
    BodySweep sweep = begin_sweep(fighter, room, dt);
    state->wall_direction = 0;
    for (i32 i = 0; i < sweep.step_count; i++)
    {
        sweep_horizontally(&sweep, state, room);
        sweep_vertically(&sweep, state, room);
    }
    state->pos.x = clampf(sweep.pos.x, 0, room->width_tiles * TILE_SIZE - PLAYER_WIDTH);
    state->pos.y = sweep.pos.y;
    state->grounded = sweep.grounded;
    apply_surface_contact(state);

    if (body_overlaps_tile(room, sweep.pos.x, sweep.pos.y, PLAYER_HEIGHT, TILE_HAZARD))
        stop_on_hazard(state);
}
