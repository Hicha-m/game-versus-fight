#include <math.h>
#include <string.h>

#include "ai_internal.h"

bool ai_init(AIController *ai)
{
    if (!ai)
        return false;
    memset(ai, 0, sizeof(*ai));
    ai->enabled = true;
    ai->difficulty = AI_DIFFICULTY_MEDIUM;
    ai_set_seed(ai, 0);
    return true;
}

void ai_shutdown(AIController *ai)
{
    (void)ai;
}

void ai_set_difficulty(AIController *ai, AIDifficulty difficulty)
{
    if (ai)
        ai->difficulty = difficulty;
}

static void tick_down(f32 *timer, f32 dt)
{
    *timer = fmaxf(0, *timer - dt);
}

static void update_timers(AIController *ai, f32 dt)
{
    tick_down(&ai->duel.plan_timer, dt);
    tick_down(&ai->duel.guard_timer, dt);
    tick_down(&ai->duel.windup_timer, dt);
    tick_down(&ai->duel.reflex_timer, dt);
    tick_down(&ai->travel.route_timer, dt);
    tick_down(&ai->travel.steering_timer, dt);
    tick_down(&ai->travel.detour_timer, dt);
}

PlayerCommand ai_think(AIController *ai, const Arena *arena, const CombatState *combat,
                       i32 self_index, f32 dt)
{
    PlayerCommand idle = ai_walk_command(0);
    if (!ai || !ai->enabled || !arena || !combat || self_index < 0 || self_index >= MAX_PLAYERS ||
        !arena_get_current_room_const(arena))
        return idle;
    if (!combat->fighters[self_index].state.alive)
    {
        ai->perception.count = 0;
        return idle;
    }
    ai_observe(ai, arena, combat, self_index);
    update_timers(ai, dt);
    AIContext ctx = ai_build_context(ai, arena, combat, self_index, dt);
    if (ctx.self->state.is_stunned)
        return ai_walk_command(-ctx.toward);
    return ai_pursue_objective(&ctx);
}
