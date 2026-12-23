#include <string.h>

#include "game_internal.h"

#define ROOM_ENTRY_MARGIN 16.0f

static i32 runner_for_direction(i32 push_direction)
{
    return push_direction > 0 ? 0 : 1;
}

static bool cross_room_exit(Game *game)
{
    i32 direction = game->room_push_direction;
    if (direction == 0)
        return false;
    const FighterState *runner = &game->combat.fighters[runner_for_direction(direction)].state;
    if (!runner->alive)
        return false;
    if (direction > 0)
        return arena_can_transition_right(&game->arena, &runner->pos) &&
               arena_transition_right(&game->arena);
    return arena_can_transition_left(&game->arena, &runner->pos) &&
           arena_transition_left(&game->arena);
}

static void place_runner_at_entry(FighterState *runner, const Room *room, bool from_left)
{
    f32 room_width = (f32)(room->width_tiles * TILE_SIZE);
    runner->pos.x = from_left ? ROOM_ENTRY_MARGIN : room_width - PLAYER_WIDTH - ROOM_ENTRY_MARGIN;
    runner->pos.y = room->spawns.attacker_spawn.y;
    combat_safe_spawn(room, runner->pos.x, &runner->pos);
}

static void send_defender_to_respawn(CombatState *combat, const Room *room, i32 defender)
{
    FighterState *state = &combat->fighters[defender].state;
    if (state->alive)
        combat->respawn_timers[defender] = 0;
    state->alive = false;
    state->action = FIGHTER_ACTION_DEAD;
    state->pos.y = (f32)(room->height_tiles * TILE_SIZE);
}

static void clear_loose_swords(CombatState *combat)
{
    combat->thrown_sword.active = false;
    combat->second_thrown_sword.active = false;
    memset(combat->ground_swords, 0, sizeof(combat->ground_swords));
}

void game_handle_room_transitions(Game *game)
{
    if (!cross_room_exit(game))
        return;
    CombatState *combat = &game->combat;
    i32 runner = runner_for_direction(game->room_push_direction);
    const Room *room = arena_get_current_room_const(&game->arena);
    game->match_stats.room_progress = game->arena.current_room;
    combat->runner_index = runner;
    place_runner_at_entry(&combat->fighters[runner].state, room, runner == 0);
    send_defender_to_respawn(combat, room, 1 - runner);
    clear_loose_swords(combat);
}

i32 game_find_winner(const Game *game)
{
    const Arena *arena = &game->arena;
    const RoomTransition *exits = &arena_get_current_room_const(arena)->transition;
    const FighterState *first = &game->combat.fighters[0].state;
    const FighterState *second = &game->combat.fighters[1].state;
    bool in_first_room = arena->current_room == 0;
    bool in_last_room = arena->current_room == arena->room_count - 1;

    if (in_last_room && game->room_push_direction > 0 && first->alive &&
        first->pos.x + PLAYER_WIDTH >= exits->right_trigger_x)
        return 0;
    if (in_first_room && game->room_push_direction < 0 && second->alive &&
        second->pos.x <= exits->left_trigger_x)
        return 1;
    return -1;
}
