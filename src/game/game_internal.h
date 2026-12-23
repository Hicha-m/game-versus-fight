#ifndef GAME_INTERNAL_H
#define GAME_INTERNAL_H

#include "game/game.h"

void game_start_match(Game *game);
void game_update_match(Game *game, const FrameInput *input, f32 dt);

void game_build_player_command_from_input(PlayerCommand *out_cmd, const PlayerInput *input);
void game_collect_commands(Game *game, const FrameInput *input,
                           PlayerCommand out_commands[MAX_PLAYERS], f32 dt);

void game_handle_room_transitions(Game *game);
i32 game_find_winner(const Game *game);

#endif
