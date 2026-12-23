#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game/game.h"
#include "game/game_internal.h"

#define THEME_COUNT 4
#define PROCEDURAL_MAP_COUNT 8
#define PROCEDURAL_DIFFICULTIES 11
#define PROCEDURAL_SEED_STEP 37u
#define MATCH_LIMIT_SECONDS 180.0f
#define STILL_DISTANCE 8.0f
#define LONGEST_STILLNESS_SECONDS 8.0f
#define FINISHED_SHARE 0.95f
#define SIDE_SHARE_LIMIT 0.60f
#define LEVEL_WIN_SHARE 0.60f
#define EXPERT_OVER_EASY_SHARE 0.85f
#define SOLO_DEATH_SHARE 0.10f
#define DECISION_LIMIT_SECONDS 0.001
#define CROSSING_MAP_COUNT 20
#define CROSSING_SLACK 1.25f
#define CROSSING_MARGIN_SECONDS 2.0f

typedef struct Sample
{
    i32 handmade_rounds;
    i32 procedural_rounds;
} Sample;

typedef struct Tally
{
    i32 matches;
    i32 unfinished;
    i32 wins_by_side[MAX_PLAYERS];
    i32 wins_by_strongest;
    i32 deaths;
    i32 solo_deaths;
    i32 parries;
    i32 disarms;
    i32 throws;
    f32 seconds;
    f32 longest_stillness;
} Tally;

typedef struct Watch
{
    Vec2 anchors[MAX_PLAYERS];
    f32 still_time[MAX_PLAYERS];
    bool sword_in_flight[MAX_PLAYERS];
} Watch;

typedef struct MatchSetup
{
    ArenaOptions options;
    AIDifficulty levels[MAX_PLAYERS];
    u32 seed;
} MatchSetup;

static Game game;

static void start_match(const MatchSetup *setup)
{
    assert(game_init(&game));
    game_set_arena_options(&game, &setup->options);
    assert(game_regenerate_arena(&game));
    game_start_match(&game);
    for (u32 i = 0; i < MAX_PLAYERS; i++)
    {
        game.combat.fighters[i].controller.type = CONTROLLER_AI;
        ai_set_difficulty(&game.ai_controllers[i], setup->levels[i]);
        ai_set_seed(&game.ai_controllers[i], setup->seed * MAX_PLAYERS + i);
    }
}

static void count_events(Tally *tally)
{
    for (i32 i = 0; i < game.combat.event_count; i++)
    {
        const CombatEvent *event = &game.combat.events[i];
        tally->parries += event->type == COMBAT_EVENT_PARRY;
        tally->disarms += event->type == COMBAT_EVENT_DISARM;
        tally->deaths += event->type == COMBAT_EVENT_DEATH;
        tally->solo_deaths += event->type == COMBAT_EVENT_DEATH && event->actor < 0;
    }
}

static void watch_fighter(Tally *tally, Watch *watch, i32 index)
{
    const FighterState *state = &game.combat.fighters[index].state;
    const ThrownSword *sword =
        index == 0 ? &game.combat.thrown_sword : &game.combat.second_thrown_sword;
    tally->throws += sword->active && !watch->sword_in_flight[index];
    watch->sword_in_flight[index] = sword->active;

    f32 moved =
        hypotf(state->pos.x - watch->anchors[index].x, state->pos.y - watch->anchors[index].y);
    if (state->alive && moved < STILL_DISTANCE)
        watch->still_time[index] += FIXED_DT;
    else
    {
        watch->still_time[index] = 0;
        watch->anchors[index] = state->pos;
    }
    tally->longest_stillness = fmaxf(tally->longest_stillness, watch->still_time[index]);
}

static i32 play_match(const MatchSetup *setup, Tally *tally)
{
    static const FrameInput no_input;
    Watch watch = {0};
    start_match(setup);
    f32 elapsed = 0;
    for (; elapsed < MATCH_LIMIT_SECONDS && game.phase == GAME_PHASE_MATCH; elapsed += FIXED_DT)
    {
        game_update(&game, &no_input, FIXED_DT);
        count_events(tally);
        for (i32 i = 0; i < MAX_PLAYERS; i++)
            watch_fighter(tally, &watch, i);
    }
    i32 winner = game.phase == GAME_PHASE_VICTORY ? game.victory_winner_index : -1;
    game_shutdown(&game);
    tally->matches++;
    tally->seconds += elapsed;
    tally->unfinished += winner < 0;
    if (winner >= 0)
        tally->wins_by_side[winner]++;
    return winner;
}

static ArenaOptions handmade_map(i32 index)
{
    ArenaOptions options = arena_options_default();
    options.theme = (ArenaTheme)(index % THEME_COUNT);
    return options;
}

static ArenaOptions procedural_map(i32 index)
{
    ArenaOptions options = arena_options_procedural((u32)index * PROCEDURAL_SEED_STEP + 1,
                                                    (index * 3) % PROCEDURAL_DIFFICULTIES);
    options.theme = (ArenaTheme)(index % THEME_COUNT);
    return options;
}

static void play_both_sides(ArenaOptions options, AIDifficulty strong, AIDifficulty weak, u32 seed,
                            Tally *tally)
{
    for (i32 strong_side = 0; strong_side < MAX_PLAYERS; strong_side++)
    {
        MatchSetup setup = {.options = options, .seed = seed + (u32)strong_side};
        setup.levels[strong_side] = strong;
        setup.levels[1 - strong_side] = weak;
        tally->wins_by_strongest += play_match(&setup, tally) == strong_side;
    }
}

static f32 share(i32 part, i32 total)
{
    return total > 0 ? (f32)part / (f32)total : 0;
}

static i32 finished(const Tally *tally)
{
    return tally->matches - tally->unfinished;
}

static void print_tally(const char *label, const Tally *tally)
{
    printf("%-18s n=%d unfinished=%d strongest=%.0f%% first_side=%.0f%% solo=%.1f%% "
           "parries=%d disarms=%d throws=%d mean=%.0fs still=%.1fs\n",
           label, tally->matches, tally->unfinished,
           100 * share(tally->wins_by_strongest, finished(tally)),
           100 * share(tally->wins_by_side[0], finished(tally)),
           100 * share(tally->solo_deaths, tally->deaths), tally->parries, tally->disarms,
           tally->throws, tally->seconds / (f32)tally->matches, tally->longest_stillness);
}

static Tally play_pair(AIDifficulty strong, AIDifficulty weak, Sample sample)
{
    static const char *const names[AI_DIFFICULTY_COUNT] = {"easy", "medium", "hard", "expert"};
    Tally tally = {0};
    u32 seed = 1;
    for (i32 i = 0; i < sample.handmade_rounds * THEME_COUNT; i++, seed += MAX_PLAYERS)
        play_both_sides(handmade_map(i), strong, weak, seed, &tally);
    for (i32 i = 0; i < sample.procedural_rounds * PROCEDURAL_MAP_COUNT; i++, seed += MAX_PLAYERS)
        play_both_sides(procedural_map(i % PROCEDURAL_MAP_COUNT), strong, weak, seed, &tally);
    char label[32];
    snprintf(label, sizeof(label), "%s-%s", names[strong], names[weak]);
    print_tally(label, &tally);
    return tally;
}

static void add_tally(Tally *total, const Tally *part)
{
    total->matches += part->matches;
    total->unfinished += part->unfinished;
    total->wins_by_side[0] += part->wins_by_side[0];
    total->wins_by_side[1] += part->wins_by_side[1];
    total->wins_by_strongest += part->wins_by_strongest;
    total->deaths += part->deaths;
    total->solo_deaths += part->solo_deaths;
    total->parries += part->parries;
    total->disarms += part->disarms;
    total->throws += part->throws;
    total->seconds += part->seconds;
    total->longest_stillness = fmaxf(total->longest_stillness, part->longest_stillness);
}

static void check_play_quality(const Tally *total)
{
    print_tally("total", total);
    assert(share(finished(total), total->matches) > FINISHED_SHARE);
    assert(share(total->solo_deaths, total->deaths) < SOLO_DEATH_SHARE);
    assert(total->parries > 0 && total->disarms > 0 && total->throws > 0);
    assert(total->longest_stillness < LONGEST_STILLNESS_SECONDS);
}

static void levels_are_ranked(Sample sample)
{
    static const struct
    {
        AIDifficulty strong;
        AIDifficulty weak;
        f32 least_share;
    } duels[] = {
        {AI_DIFFICULTY_MEDIUM, AI_DIFFICULTY_EASY, LEVEL_WIN_SHARE},
        {AI_DIFFICULTY_HARD, AI_DIFFICULTY_MEDIUM, LEVEL_WIN_SHARE},
        {AI_DIFFICULTY_EXPERT, AI_DIFFICULTY_HARD, LEVEL_WIN_SHARE},
        {AI_DIFFICULTY_EXPERT, AI_DIFFICULTY_EASY, EXPERT_OVER_EASY_SHARE},
    };
    enum
    {
        DUEL_COUNT = sizeof(duels) / sizeof(duels[0])
    };
    Tally total = {0};
    f32 shares[DUEL_COUNT];
    for (i32 i = 0; i < DUEL_COUNT; i++)
    {
        Tally tally = play_pair(duels[i].strong, duels[i].weak, sample);
        shares[i] = share(tally.wins_by_strongest, finished(&tally));
        add_tally(&total, &tally);
    }
    check_play_quality(&total);
    for (i32 i = 0; i < DUEL_COUNT; i++)
        assert(shares[i] >= duels[i].least_share);
}

static void sides_are_fair(Sample sample)
{
    Tally total = {0};
    for (i32 level = 0; level < AI_DIFFICULTY_COUNT; level++)
    {
        Tally tally = play_pair((AIDifficulty)level, (AIDifficulty)level, sample);
        add_tally(&total, &tally);
    }
    check_play_quality(&total);
    assert(share(total.wins_by_side[0], finished(&total)) <= SIDE_SHARE_LIMIT);
    assert(share(total.wins_by_side[1], finished(&total)) <= SIDE_SHARE_LIMIT);
}

static void same_seed_gives_same_match(void)
{
    MatchSetup setup = {.options = procedural_map(1),
                        .levels = {AI_DIFFICULTY_EXPERT, AI_DIFFICULTY_HARD},
                        .seed = 11};
    Tally first = {0};
    Tally second = {0};
    assert(play_match(&setup, &first) == play_match(&setup, &second));
    assert(first.seconds == second.seconds && first.deaths == second.deaths &&
           first.parries == second.parries && first.throws == second.throws);
}

static f32 straight_run_seconds(void)
{
    i32 tiles = game.arena.rooms[ROOM_COUNT / 2].width_tiles / 2;
    for (i32 room = ROOM_COUNT / 2 + 1; room < ROOM_COUNT; room++)
        tiles += game.arena.rooms[room].width_tiles;
    return (f32)(tiles * TILE_SIZE) / PLAYER_MOVE_SPEED;
}

static void lone_runner_reaches_exit(ArenaOptions options, i32 runner)
{
    static const FrameInput no_input;
    MatchSetup setup = {
        .options = options, .levels = {AI_DIFFICULTY_MEDIUM, AI_DIFFICULTY_MEDIUM}, .seed = 1};
    start_match(&setup);
    f32 limit = straight_run_seconds() * CROSSING_SLACK + CROSSING_MARGIN_SECONDS;
    f32 elapsed = 0;
    for (; elapsed < limit && game.phase == GAME_PHASE_MATCH; elapsed += FIXED_DT)
    {
        game.combat.runner_index = runner;
        game.combat.fighters[1 - runner].state.alive = false;
        game.combat.respawn_timers[1 - runner] = 0;
        game_update(&game, &no_input, FIXED_DT);
        assert(game.combat.fighters[runner].state.alive);
    }
    assert(game.phase == GAME_PHASE_VICTORY && game.victory_winner_index == runner);
    game_shutdown(&game);
}

static void every_map_is_crossed(void)
{
    for (i32 runner = 0; runner < MAX_PLAYERS; runner++)
    {
        for (i32 theme = 0; theme < THEME_COUNT; theme++)
            lone_runner_reaches_exit(handmade_map(theme), runner);
        for (i32 map = 0; map < CROSSING_MAP_COUNT; map++)
            lone_runner_reaches_exit(procedural_map(map), runner);
    }
}

static void decisions_are_fast(void)
{
    static const FrameInput no_input;
    const i32 ticks = 600;
    MatchSetup setup = {.options = procedural_map(2),
                        .levels = {AI_DIFFICULTY_EXPERT, AI_DIFFICULTY_EXPERT},
                        .seed = 5};
    start_match(&setup);
    clock_t spent = 0;
    for (i32 tick = 0; tick < ticks; tick++)
    {
        AIController probe = game.ai_controllers[0];
        clock_t start = clock();
        ai_think(&probe, &game.arena, &game.combat, 0, FIXED_DT);
        spent += clock() - start;
        game_update(&game, &no_input, FIXED_DT);
    }
    game_shutdown(&game);
    f64 mean = (f64)spent / CLOCKS_PER_SEC / ticks;
    printf("mean decision time %.1f us\n", mean * 1e6);
    assert(mean < DECISION_LIMIT_SECONDS);
}

int main(int argc, char **argv)
{
    bool mirror = argc > 1 && strcmp(argv[1], "mirror") == 0;
    i32 scale = argc > 2 ? atoi(argv[2]) : 1;
    Sample ranked = {7 * scale, scale};
    Sample mirrored = {5 * scale, scale};
    if (mirror)
    {
        same_seed_gives_same_match();
        every_map_is_crossed();
        decisions_are_fast();
        sides_are_fair(mirrored);
    }
    else
        levels_are_ranked(ranked);
    return 0;
}
