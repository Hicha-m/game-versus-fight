#include <string.h>

#include "game_internal.h"

#define CLOUD_SUPPORT_DURATION 0.45f
#define AI_ARENA_SEED_FACTOR 7919u

static void seed_ai_controllers(Game *game)
{
    game->matches_started++;
    for (u32 i = 0; i < MAX_PLAYERS; i++)
        ai_set_seed(&game->ai_controllers[i], game->arena_options.seed * AI_ARENA_SEED_FACTOR +
                                                  game->matches_started * MAX_PLAYERS + i);
}

void game_start_match(Game *game)
{
    seed_ai_controllers(game);
    arena_set_middle_room(&game->arena);
    memset(&game->match_stats, 0, sizeof(game->match_stats));
    game->victory_winner_index = -1;
    game->victory_time = 0;
    game->room_push_direction = 0;
    game->phase = GAME_PHASE_MATCH;
    combat_reset_round(&game->combat, &game->arena);
}

static void wear_cloud_under(Room *room, const FighterState *state, f32 dt)
{
    if (!state->alive || !state->grounded)
        return;
    i32 column = (i32)((state->pos.x + PLAYER_WIDTH / 2) / TILE_SIZE);
    i32 row = (i32)((state->pos.y + PLAYER_HEIGHT + 1) / TILE_SIZE);
    if (room_get_tile(room, column, row) != TILE_CLOUD)
        return;
    room->cloud_timers[column] += dt;
    if (room->cloud_timers[column] > CLOUD_SUPPORT_DURATION)
        room->tiles[row][column] = TILE_EMPTY;
}

static void count_event(Game *game, const CombatEvent *event)
{
    MatchStats *stats = &game->match_stats;
    if (event->type == COMBAT_EVENT_ATTACK || event->type == COMBAT_EVENT_DISARM)
        game->audio_events |= AUDIO_EVENT_CLASH;
    if (event->type == COMBAT_EVENT_DISARM)
        stats->disarms[event->actor]++;
    if (event->type != COMBAT_EVENT_DEATH)
        return;
    game->audio_events |= AUDIO_EVENT_DEATH;
    if (event->actor >= 0)
        stats->kills[event->actor]++;
}

static i32 runner_after_death(i32 runner, const CombatEvent *event)
{
    if (event->type != COMBAT_EVENT_DEATH)
        return runner;
    if (event->actor >= 0)
        return event->actor;
    return runner == event->target ? -1 : runner;
}

static void apply_combat_events(Game *game)
{
    CombatState *combat = &game->combat;
    i32 runner = combat->runner_index;
    for (i32 i = 0; i < combat->event_count; i++)
    {
        count_event(game, &combat->events[i]);
        runner = runner_after_death(runner, &combat->events[i]);
    }
    if (runner >= 0 && !combat->fighters[runner].state.alive)
        runner = -1;
    combat->runner_index = runner;
    combat->kill_happened = false;
    game->room_push_direction = runner < 0 ? 0 : runner == 0 ? 1 : -1;
}

static void declare_winner(Game *game, i32 winner)
{
    game->match_stats.rounds_played++;
    game->match_stats.wins[winner]++;
    game->audio_events |= AUDIO_EVENT_CLASH;
    game->victory_winner_index = winner;
    game->phase = GAME_PHASE_VICTORY;
}

void game_update_match(Game *game, const FrameInput *input, f32 dt)
{
    PlayerCommand commands[MAX_PLAYERS];
    game_collect_commands(game, input, commands, dt);

    Room *room = arena_get_current_room(&game->arena);
    for (i32 i = 0; i < MAX_PLAYERS; i++)
        wear_cloud_under(room, &game->combat.fighters[i].state, dt);

    combat_step(&game->combat, &game->arena, &commands[0], &commands[1], dt);
    apply_combat_events(game);
    game_handle_room_transitions(game);

    i32 winner = game_find_winner(game);
    if (winner >= 0)
        declare_winner(game, winner);
}
