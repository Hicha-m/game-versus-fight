#include <math.h>

#include "combat_internal.h"

#define MAX_SEPARATION_PER_STEP 8.0f

static bool blocks_passage(const Fighter *fighter)
{
    return fighter->state.alive && fighter->state.grounded && !fighter->state.knocked_down &&
           fighter->state.action != FIGHTER_ACTION_ROLL;
}

static f32 horizontal_overlap(const Fighter *left, const Fighter *right)
{
    RectF a = fighter_get_body_rect(left), b = fighter_get_body_rect(right);
    bool same_height = a.y < b.y + b.h && b.y < a.y + a.h;
    return same_height ? fmaxf(0, a.x + a.w - b.x) : 0;
}

static void push_body(Fighter *fighter, const Room *room, f32 distance)
{
    f32 x = fighter->state.pos.x + distance;
    f32 max_x = room->width_tiles * TILE_SIZE - PLAYER_WIDTH;
    if (x >= 0 && x <= max_x && !room_body_hits(room, x, fighter->state.pos.y))
        fighter->state.pos.x = x;
}

void combat_separate_bodies(CombatState *combat, const Room *room)
{
    Fighter *fighters = combat->fighters;
    if (!blocks_passage(&fighters[0]) || !blocks_passage(&fighters[1]))
        return;
    i32 left_index = fighters[0].state.pos.x <= fighters[1].state.pos.x ? 0 : 1;
    Fighter *left = &fighters[left_index], *right = &fighters[1 - left_index];
    f32 overlap = horizontal_overlap(left, right);
    if (overlap <= 0)
        return;

    f32 left_push = fmaxf(0, left->state.vel.x);
    f32 right_push = fmaxf(0, -right->state.vel.x);
    f32 total_push = left_push + right_push;
    f32 left_share = total_push > 0 ? left_push / total_push : 0.5f;
    push_body(left, room, -fminf(overlap * left_share, MAX_SEPARATION_PER_STEP));
    push_body(right, room, fminf(overlap * (1 - left_share), MAX_SEPARATION_PER_STEP));
}
