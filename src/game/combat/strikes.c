#include <math.h>

#include "combat_internal.h"

#define PARRY_RECOIL_SPEED 120.0f
#define PARRY_RECOVERY_DURATION 0.30f
#define PUNCH_KNOCKBACK_SPEED 120.0f
#define PUNCH_COMBO_WINDOW 0.8f
#define PUNCHES_TO_KNOCK_DOWN 2
#define PUNCH_STUN_DURATION 0.16f
#define KNOCK_DOWN_DURATION 0.7f
#define EXECUTION_RANGE 24.0f
#define DISARM_CROSSING_OVERLAP 12.0f

typedef enum StrikeOutcome
{
    STRIKE_MISSES,
    STRIKE_PARRIED,
    STRIKE_KILLS,
    STRIKE_EXECUTES,
    STRIKE_KICKS,
    STRIKE_PUNCHES,
    STRIKE_WASTED
} StrikeOutcome;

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

static void parry(CombatState *combat, i32 attacker_index)
{
    FighterState *attacker = &combat->fighters[attacker_index].state;
    FighterState *defender = &combat->fighters[1 - attacker_index].state;
    attacker->is_attacking = false;
    attacker->vel.x = attacker->facing_right ? -PARRY_RECOIL_SPEED : PARRY_RECOIL_SPEED;
    attacker->parry_recovery_timer = PARRY_RECOVERY_DURATION;
    defender->is_parrying = true;
    combat_emit(combat, COMBAT_EVENT_PARRY, 1 - attacker_index, attacker_index);
}

static void disarm(CombatState *combat, i32 actor, i32 target)
{
    FighterState *state = &combat->fighters[target].state;
    combat_drop_sword(combat, state->pos);
    state->has_sword = false;
    state->is_attacking = false;
    combat_emit(combat, COMBAT_EVENT_DISARM, actor, target);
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

static StrikeOutcome thrust_outcome(const Fighter *attacker, const Fighter *defender)
{
    if (!blade_touches_body(attacker, defender))
        return STRIKE_MISSES;
    bool parried = blade_is_lethal(defender) && blades_on_same_line(attacker, defender) &&
                   is_facing(defender, attacker);
    return parried ? STRIKE_PARRIED : STRIKE_KILLS;
}

static StrikeOutcome strike_outcome(const Fighter *attacker, const Fighter *defender)
{
    if (!blade_is_striking(attacker) || attacker->state.is_stunned ||
        defender->state.invincibility_timer > 0)
        return STRIKE_MISSES;
    bool kick = is_kick(attacker);
    if (!kick && blade_is_lethal(attacker))
        return thrust_outcome(attacker, defender);
    if (!punch_reaches(attacker, defender))
        return STRIKE_MISSES;
    if (!defender->state.knocked_down)
        return kick ? STRIKE_KICKS : STRIKE_PUNCHES;
    f32 distance = fabsf(attacker->state.pos.x - defender->state.pos.x);
    return attacker->state.crouching || distance < EXECUTION_RANGE ? STRIKE_EXECUTES
                                                                   : STRIKE_WASTED;
}

static void apply_strike(CombatState *combat, i32 attacker_index, StrikeOutcome outcome)
{
    if (outcome == STRIKE_MISSES)
        return;
    if (outcome == STRIKE_PARRIED)
        parry(combat, attacker_index);
    if (outcome == STRIKE_KILLS || outcome == STRIKE_EXECUTES)
        combat_record_kill(combat, attacker_index, 1 - attacker_index, true);
    if (outcome == STRIKE_PUNCHES || outcome == STRIKE_KICKS)
        punch(combat, attacker_index, outcome == STRIKE_KICKS);
    if (outcome != STRIKE_KILLS)
        combat->fighters[attacker_index].state.is_attacking = false;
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
    const Fighter *fighters = combat->fighters;
    bool impaled[MAX_PLAYERS] = {is_impaled(&fighters[0], &fighters[1]),
                                 is_impaled(&fighters[1], &fighters[0])};
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        if (impaled[i])
            combat_record_kill(combat, 1 - i, i, true);
}

static void resolve_strikes(CombatState *combat)
{
    const Fighter *fighters = combat->fighters;
    StrikeOutcome outcomes[MAX_PLAYERS] = {strike_outcome(&fighters[0], &fighters[1]),
                                           strike_outcome(&fighters[1], &fighters[0])};
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        apply_strike(combat, i, outcomes[i]);
}

void combat_resolve_attacks(CombatState *combat)
{
    if (!both_alive(combat) || resolve_guard_crossing(combat))
        return;
    resolve_impalements(combat);
    if (both_alive(combat))
        resolve_strikes(combat);
    if (!combat->fighters[0].state.alive && !combat->fighters[1].state.alive)
        combat->kill_counts_for_progress = false;
}
