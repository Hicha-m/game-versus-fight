#include "combat_internal.h"

FighterAction sword_line_to_attack_action(SwordLine line)
{
    switch (line)
    {
    case SWORD_LINE_HIGH:
        return FIGHTER_ACTION_ATTACK_HIGH;
    case SWORD_LINE_LOW:
        return FIGHTER_ACTION_ATTACK_LOW;
    case SWORD_LINE_MID:
    default:
        return FIGHTER_ACTION_ATTACK_MID;
    }
}

void fighter_sync_action(Fighter *fighter)
{
    FighterState *s = &fighter->state;
    if (!s->alive)
    {
        s->action = FIGHTER_ACTION_DEAD;
        s->is_attacking = false;
        s->is_stunned = false;
        return;
    }
    if (s->is_stunned)
    {
        s->action = s->knocked_down ? FIGHTER_ACTION_KNOCKED_DOWN : FIGHTER_ACTION_STUN;
        s->is_attacking = false;
        return;
    }
    if (s->is_attacking)
    {
        if (s->action != FIGHTER_ACTION_DIVE_KICK && s->action != FIGHTER_ACTION_SWEEP)
            s->action = sword_line_to_attack_action(s->sword_line);
        return;
    }
    if (s->action_duration > 0 &&
        (s->action == FIGHTER_ACTION_ROLL || s->action == FIGHTER_ACTION_THROW))
        return;
    if (s->crouching && s->grounded)
    {
        s->action = FIGHTER_ACTION_CROUCH;
        return;
    }
    if (s->wall_direction && !s->grounded)
    {
        s->action = FIGHTER_ACTION_WALL_SLIDE;
        return;
    }
    s->action = !s->grounded ? (s->vel.y < 0 ? FIGHTER_ACTION_JUMP : FIGHTER_ACTION_FALL)
                             : (s->move_hold_time >= RUN_HOLSTER_DELAY ? FIGHTER_ACTION_RUN
                                                                       : FIGHTER_ACTION_IDLE);
}
