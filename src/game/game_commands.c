#include "game_internal.h"

void game_build_player_command_from_input(PlayerCommand *out_cmd, const PlayerInput *input)
{
    const InputState *actions = input->actions;
    bool throws = actions[ACTION_UP].down && actions[ACTION_THRUST].pressed;
    bool moving = actions[ACTION_LEFT].down || actions[ACTION_RIGHT].down;
    bool rolls = actions[ACTION_DOWN].pressed && moving;

    *out_cmd = (PlayerCommand){
        .right_pressed = actions[ACTION_RIGHT].down,
        .left_pressed = actions[ACTION_LEFT].down,
        .up_pressed = actions[ACTION_UP].pressed,
        .down_pressed = actions[ACTION_DOWN].pressed,
        .jump_pressed = actions[ACTION_JUMP].pressed && !rolls,
        .roll_pressed = rolls,
        .thrust_pressed = actions[ACTION_THRUST].pressed && !throws,
        .throw_pressed = actions[ACTION_THROW].pressed || throws,
        .target_sword_line = SWORD_LINE_MID,
        .crouch_held = actions[ACTION_DOWN].down,
        .up_held = actions[ACTION_UP].down,
    };
}

void game_collect_commands(Game *game, const FrameInput *input,
                           PlayerCommand out_commands[MAX_PLAYERS], f32 dt)
{
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        if (game->combat.fighters[i].controller.type == CONTROLLER_HUMAN)
            game_build_player_command_from_input(&out_commands[i], &input->players[i]);
        else
            out_commands[i] = ai_think(&game->ai_controllers[i], &game->arena, &game->combat, i, dt,
                                       game->match_stats.kills);
    }
}
