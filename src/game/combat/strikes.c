#include <math.h>

#include "combat_internal.h"

#define PARRY_RECOIL_SPEED 90.0f
#define PUNCH_KNOCKBACK_SPEED 120.0f
#define PUNCH_COMBO_WINDOW 0.8f
#define PUNCHES_TO_KNOCK_DOWN 2
#define PUNCH_STUN_DURATION 0.16f
#define KNOCK_DOWN_DURATION 0.7f
#define EXECUTION_RANGE 24.0f
#define DISARM_CROSSING_OVERLAP 12.0f

static bool is_facing(const Fighter *fighter, const Fighter *target)
{
    return fighter->state.facing_right ? target->state.pos.x > fighter->state.pos.x
                                       : target->state.pos.x < fighter->state.pos.x;
}

static bool charges_toward(const Fighter *runner, const Fighter *target)
{
    f32 speed = runner->state.vel.x;
    return !runner->state.grounded || (speed > 0 && runner->state.pos.x < target->state.pos.x) ||
           (speed < 0 && runner->state.pos.x > target->state.pos.x);
}

static bool blades_block_each_other(const Fighter *first, const Fighter *second)
{
    return blade_is_lethal(first) && blade_is_lethal(second) &&
           fabsf(combat_sword_y(first) - combat_sword_y(second)) < SAME_LINE_TOLERANCE &&
           first->state.facing_right != second->state.facing_right;
}

static bool is_impaled(const Fighter *runner, const Fighter *blade_owner)
{
    const FighterState *state = &runner->state;
    bool standing_still = state->grounded && fabsf(state->vel.x) < 1 && !state->crouching;
    if (state->is_attacking || state->invincibility_timer > 0 || standing_still)
        return false;
    return blade_is_lethal(blade_owner) && charges_toward(runner, blade_owner) &&
           !blades_block_each_other(runner, blade_owner) && blade_touches_body(blade_owner, runner);
}

static bool punch_reaches(const Fighter *attacker, const Fighter *defender)
{
    f32 dx = defender->state.pos.x - attacker->state.pos.x;
    f32 dy = defender->state.pos.y - attacker->state.pos.y;
    return fabsf(dx) <= SWORD_THRUST_RANGE_X * ATTACK_RANGE_UNARMED_MULTIPLIER &&
           fabsf(dy) <= SWORD_HIT_RANGE_Y * ATTACK_HEIGHT_UNARMED_MULTIPLIER &&
           (attacker->state.facing_right ? dx >= 0 : dx <= 0);
}

static bool is_kick(const Fighter *attacker)
{
    return attacker->state.action == FIGHTER_ACTION_SWEEP ||
           attacker->state.action == FIGHTER_ACTION_DIVE_KICK;
}

static void resolve_thrust(CombatState *combat, i32 attacker_index)
{
    i32 defender_index = 1 - attacker_index;
    Fighter *attacker = &combat->fighters[attacker_index];
    Fighter *defender = &combat->fighters[defender_index];
    bool parried = blade_is_lethal(defender) && blades_on_same_line(attacker, defender) &&
                   is_facing(defender, attacker);
    if (!parried)
    {
        combat_record_kill(combat, attacker_index, defender_index, true);
        return;
    }
    attacker->state.is_attacking = false;
    attacker->state.vel.x = attacker->state.facing_right ? -PARRY_RECOIL_SPEED : PARRY_RECOIL_SPEED;
    defender->state.vel.x = -attacker->state.vel.x;
    defender->state.is_parrying = true;
    combat_emit(combat, COMBAT_EVENT_PARRY, defender_index, attacker_index);
}

static void disarm(CombatState *combat, i32 actor, i32 target)
{
    FighterState *state = &combat->fighters[target].state;
    combat_drop_sword(combat, state->pos);
    state->has_sword = false;
    state->is_attacking = false;
    combat_emit(combat, COMBAT_EVENT_DISARM, actor, target);
}

static void hit_knocked_down(CombatState *combat, i32 attacker_index)
{
    i32 defender_index = 1 - attacker_index;
    FighterState *attacker = &combat->fighters[attacker_index].state;
    f32 distance = fabsf(attacker->pos.x - combat->fighters[defender_index].state.pos.x);
    if (attacker->crouching || distance < EXECUTION_RANGE)
        combat_record_kill(combat, attacker_index, defender_index, true);
}

static void punch(CombatState *combat, i32 attacker_index, bool kick)
{
    i32 defender_index = 1 - attacker_index;
    const FighterState *attacker = &combat->fighters[attacker_index].state;
    FighterState *defender = &combat->fighters[defender_index].state;
    if (defender->has_sword)
        disarm(combat, attacker_index, defender_index);
    defender->punch_hits++;
    defender->punch_timer = PUNCH_COMBO_WINDOW;
    defender->knocked_down = kick || defender->punch_hits >= PUNCHES_TO_KNOCK_DOWN;
    defender->is_stunned = true;
    defender->is_attacking = false;
    defender->stun_timer = defender->knocked_down ? KNOCK_DOWN_DURATION : PUNCH_STUN_DURATION;
    defender->action = defender->knocked_down ? FIGHTER_ACTION_KNOCKED_DOWN : FIGHTER_ACTION_STUN;
    defender->vel.x = attacker->facing_right ? PUNCH_KNOCKBACK_SPEED : -PUNCH_KNOCKBACK_SPEED;
}

static void resolve_strike(CombatState *combat, i32 attacker_index)
{
    Fighter *attacker = &combat->fighters[attacker_index];
    const Fighter *defender = &combat->fighters[1 - attacker_index];
    bool kick = is_kick(attacker);
    bool uses_blade = !kick && blade_is_lethal(attacker);
    if (!blade_is_striking(attacker) || attacker->state.is_stunned ||
        defender->state.invincibility_timer > 0)
        return;
    if (uses_blade)
    {
        if (blade_touches_body(attacker, defender))
            resolve_thrust(combat, attacker_index);
        return;
    }
    if (!punch_reaches(attacker, defender))
        return;
    if (defender->state.knocked_down)
        hit_knocked_down(combat, attacker_index);
    else
        punch(combat, attacker_index, kick);
    attacker->state.is_attacking = false;
}

static bool crosses_guard(const Fighter *actor, const Fighter *target)
{
    if (!actor->state.guard_changed || !blade_is_lethal(actor) || !blade_is_lethal(target) ||
        actor->state.facing_right == target->state.facing_right ||
        !blades_on_same_line(actor, target))
        return false;
    f32 gap = fabsf(actor->state.pos.x - target->state.pos.x) - PLAYER_WIDTH;
    f32 combined_reach = combat_sword_reach(actor) + combat_sword_reach(target);
    return gap >= 0 && gap < combined_reach - DISARM_CROSSING_OVERLAP;
}

static bool resolve_guard_crossing(CombatState *combat)
{
    const Fighter *fighters = combat->fighters;
    bool first_crosses = crosses_guard(&fighters[0], &fighters[1]);
    bool second_crosses = crosses_guard(&fighters[1], &fighters[0]);
    if (first_crosses == second_crosses)
        return false;
    i32 actor = first_crosses ? 0 : 1;
    disarm(combat, actor, 1 - actor);
    return true;
}

static bool both_alive(const CombatState *combat)
{
    return combat->fighters[0].state.alive && combat->fighters[1].state.alive;
}

static void resolve_impalements(CombatState *combat)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (both_alive(combat) && is_impaled(&combat->fighters[i], &combat->fighters[1 - i]))
            combat_record_kill(combat, 1 - i, i, true);
}

static bool is_disabled(const FighterState *state)
{
    return state->is_stunned || !state->has_sword;
}

static FighterState merge_states(const FighterState *current, const FighterState *after_first,
                                 const FighterState *after_second)
{
    if (!after_first->alive)
        return *after_first;
    if (!after_second->alive)
        return *after_second;
    if (is_disabled(after_first))
        return *after_first;
    if (is_disabled(after_second))
        return *after_second;
    FighterState merged = *current;
    merged.is_parrying = after_first->is_parrying || after_second->is_parrying;
    merged.is_attacking = after_first->is_attacking && after_second->is_attacking;
    return merged;
}

static void replay_events(CombatState *combat, const CombatState *result,
                          const CombatState *other_result)
{
    for (i32 i = 0; i < result->event_count; i++)
    {
        CombatEvent event = result->events[i];
        const FighterState *target = &other_result->fighters[event.target].state;
        combat_emit(combat, event.type, event.actor, event.target);
        if (event.type != COMBAT_EVENT_PARRY && target->has_sword)
            combat_drop_sword(combat, target->pos);
        if (event.type != COMBAT_EVENT_DEATH)
            continue;
        combat->kill_happened = true;
        combat->kill_attacker_index = event.actor;
        combat->kill_victim_index = event.target;
        combat->kill_counts_for_progress = true;
    }
}

static CombatState result_of_strike(const CombatState *combat, i32 attacker_index)
{
    CombatState result = *combat;
    result.event_count = 0;
    if (result.fighters[attacker_index].state.is_attacking)
        resolve_strike(&result, attacker_index);
    return result;
}

void combat_resolve_attacks(CombatState *combat)
{
    if (resolve_guard_crossing(combat))
        return;
    resolve_impalements(combat);
    if (!both_alive(combat))
        return;

    CombatState first = result_of_strike(combat, 0);
    CombatState second = result_of_strike(combat, 1);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        combat->fighters[i].state = merge_states(
            &combat->fighters[i].state, &first.fighters[i].state, &second.fighters[i].state);
    replay_events(combat, &first, &second);
    replay_events(combat, &second, &first);
    if (!combat->fighters[0].state.alive && !combat->fighters[1].state.alive)
        combat->kill_counts_for_progress = false;
}
