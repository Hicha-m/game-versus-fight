#include "combat_internal.h"
#include "utils/utils.h"
#include <math.h>

static void update_projectile(CombatState *combat, const Room *room, ThrownSword *sword, f32 dt)
{
    if (!combat || !room || dt <= 0)
        return;
    if (!sword->active)
        return;
    sword->age += dt;

    sword->rotation_deg += (sword->vel.x >= 0 ? 1 : -1) * THROW_PROJECTILE_SPIN_DPS * dt;
    i32 steps = (i32)ceilf(fmaxf(fabsf(sword->vel.x * dt), fabsf(sword->vel.y * dt)) / 4);
    if (steps < 1)
        steps = 1;
    for (i32 step = 0; step < steps; step++)
    {
        Vec2 before = sword->pos;
        sword->pos.x += sword->vel.x * dt / steps;
        sword->pos.y += sword->vel.y * dt / steps;
        i32 tx = (i32)floorf(sword->pos.x / TILE_SIZE), ty = (i32)floorf(sword->pos.y / TILE_SIZE);
        TileType tile = room_get_tile(room, tx, ty);
        bool outside =
            sword->pos.x < 0 || sword->pos.x >= room->width_tiles * TILE_SIZE || sword->pos.y < 0;
        bool platform = tile == TILE_PLATFORM && sword->vel.y >= 0 && before.y <= ty * TILE_SIZE;
        if (tile == TILE_HAZARD || sword->pos.y >= room->height_tiles * TILE_SIZE)
        {
            sword->active = false;
            return;
        }
        if (tile == TILE_SOLID || platform || outside)
        {
            Vec2 dropped = {clampf(before.x, 0, room->width_tiles * TILE_SIZE - PLAYER_WIDTH),
                            fmaxf(0, before.y) - PLAYER_HEIGHT};
            combat_drop_sword(combat, dropped);
            sword->active = false;
            return;
        }
    }
}

void combat_update_thrown_sword_physics(CombatState *combat, const Room *room, f32 dt)
{
    if (!combat)
        return;
    update_projectile(combat, room, &combat->thrown_sword, dt);
    update_projectile(combat, room, &combat->second_thrown_sword, dt);
}

void fighter_apply_gravity(Fighter *fighter, f32 dt)
{
    if (!fighter->state.alive)
    {
        return;
    }

    if (!fighter->state.grounded)
    {
        fighter->state.vel.y += fighter->stats.gravity * dt;
        fighter->state.vel.y =
            clampf(fighter->state.vel.y, -10000.0f, fighter->stats.max_fall_speed);

        if (!fighter->state.is_attacking && !fighter->state.is_stunned &&
            fighter->state.action_duration <= 0)
        {
            fighter->state.action =
                (fighter->state.vel.y < 0.0f) ? FIGHTER_ACTION_JUMP : FIGHTER_ACTION_FALL;
        }
    }
}

void fighter_integrate_velocity(Fighter *fighter, f32 dt)
{
    if (!fighter->state.alive)
    {
        return;
    }

    fighter->state.pos.x += fighter->state.vel.x * dt;
    fighter->state.pos.y += fighter->state.vel.y * dt;
}

bool room_body_hits_shape(const Room *room, f32 x, f32 y, f32 height)
{
    i32 x0 = (i32)floorf(x / TILE_SIZE), x1 = (i32)floorf((x + PLAYER_WIDTH - 0.01f) / TILE_SIZE);
    i32 y0 = (i32)floorf(y / TILE_SIZE), y1 = (i32)floorf((y + height - 0.01f) / TILE_SIZE);
    for (i32 ty = y0; ty <= y1; ty++)
        for (i32 tx = x0; tx <= x1; tx++)
            if (room_get_tile(room, tx, ty) == TILE_SOLID)
                return true;
    return false;
}

bool room_body_hits(const Room *room, f32 x, f32 y)
{
    return room_body_hits_shape(room, x, y, PLAYER_HEIGHT);
}

void fighter_resolve_world_collision(Fighter *f, const Room *room, f32 dt)
{
    if (!f || !room || !f->state.alive || dt <= 0)
        return;
    f32 dx = f->state.vel.x * dt, dy = f->state.vel.y * dt;
    f32 x = f->state.pos.x - dx, y = f->state.pos.y - dy;
    if (room_body_hits(room, x, y) &&
        !room_body_hits_shape(room, x, y + PLAYER_HEIGHT / 2, PLAYER_HEIGHT / 2))
        f->state.crouching = true;
    f32 offset = fighter_get_body_rect(f).y - f->state.pos.y;
    f32 height = PLAYER_HEIGHT - offset;
    f->state.wall_direction = 0;
    i32 steps = (i32)ceilf(fmaxf(fabsf(dx), fabsf(dy)) / 4.0f);
    if (steps < 1)
        steps = 1;
    bool grounded = false;
    for (i32 i = 0; i < steps; i++)
    {
        f32 nx = x + dx / steps;
        if (!room_body_hits_shape(room, nx, y + offset, height))
            x = nx;
        else
        {
            f->state.wall_direction = dx > 0 ? 1 : -1;
            dx = 0;
            f->state.vel.x = 0;
        }
        f32 ny = y + dy / steps;
        bool platform = false;
        if (dy >= 0)
        {
            i32 row = (i32)floorf((ny + PLAYER_HEIGHT + 0.01f) / TILE_SIZE);
            for (i32 tx = (i32)floorf(x / TILE_SIZE);
                 tx <= (i32)floorf((x + PLAYER_WIDTH - 0.01f) / TILE_SIZE); tx++)
            {
                TileType t = room_get_tile(room, tx, row);
                if ((t == TILE_PLATFORM || t == TILE_CLOUD || t == TILE_SOLID) &&
                    y + PLAYER_HEIGHT <= row * TILE_SIZE + 0.01f &&
                    ny + PLAYER_HEIGHT >= row * TILE_SIZE)
                {
                    ny = row * TILE_SIZE - PLAYER_HEIGHT;
                    platform = true;
                }
            }
        }
        if (platform || room_body_hits_shape(room, x, ny + offset, height))
        {
            if (dy >= 0)
                grounded = true;
            if (platform)
                y = ny;
            dy = 0;
            f->state.vel.y = 0;
        }
        else
            y = ny;
    }
    f->state.pos.x = clampf(x, 0, room->width_tiles * TILE_SIZE - PLAYER_WIDTH);
    f->state.pos.y = y;
    f->state.grounded = grounded;
    if (!grounded && f->state.wall_direction && f->state.wall_jump_lock <= 0)
        f->state.vel.y = f->state.climbing ? -140.0f : fminf(f->state.vel.y, 120.0f);
    if (grounded)
        f->state.coyote_time = DEFAULT_COYOTE_TIME;
    for (i32 ty = (i32)floorf(y / TILE_SIZE);
         ty <= (i32)floorf((y + PLAYER_HEIGHT - 0.01f) / TILE_SIZE); ty++)
        for (i32 tx = (i32)floorf(x / TILE_SIZE);
             tx <= (i32)floorf((x + PLAYER_WIDTH - 0.01f) / TILE_SIZE); tx++)
            if (room_get_tile(room, tx, ty) == TILE_HAZARD)
            {
                f->state.alive = false;
                f->state.action = FIGHTER_ACTION_DEAD;
            }
}
