#include "game/ai/ai_internal.h"
#include "game/arena/arena.h"
#include "game/combat/combat.h"
#include "test_common.h"

#define FLOOR_Y 592.0f
#define CENTER_X 760.0f
#define TICKS_PER_SECOND 60
#define THROW_TRIALS 40

typedef struct Bout
{
    Arena arena;
    CombatState combat;
    AIController ai;
} Bout;

static Bout bout;

static void start_bout(AIDifficulty difficulty, u32 seed, f32 distance)
{
    memset(&bout, 0, sizeof(bout));
    arena_init(&bout.arena);
    arena_build_default(&bout.arena);
    combat_init(&bout.combat);
    combat_reset_round(&bout.combat, &bout.arena);
    ai_init(&bout.ai);
    ai_set_difficulty(&bout.ai, difficulty);
    ai_set_seed(&bout.ai, seed);
    bout.combat.fighters[0].state.pos = (Vec2){CENTER_X, FLOOR_Y};
    bout.combat.fighters[1].state.pos = (Vec2){CENTER_X + distance, FLOOR_Y};
    bout.combat.fighters[0].state.facing_right = true;
    bout.combat.fighters[1].state.facing_right = false;
}

static PlayerCommand step_bout(const PlayerCommand *enemy)
{
    PlayerCommand command = ai_think(&bout.ai, &bout.arena, &bout.combat, 0, FIXED_DT);
    combat_step(&bout.combat, &bout.arena, &command, enemy, FIXED_DT);
    return command;
}

static int test_defaults(void)
{
    AIController ai = {0};
    TEST_ASSERT_TRUE(!ai_init(NULL));
    TEST_ASSERT_TRUE(ai_init(&ai));
    TEST_ASSERT_TRUE(ai.enabled);
    TEST_ASSERT_EQ_INT(AI_DIFFICULTY_MEDIUM, ai.difficulty);
    ai_set_difficulty(&ai, AI_DIFFICULTY_EXPERT);
    TEST_ASSERT_EQ_INT(AI_DIFFICULTY_EXPERT, ai.difficulty);
    return 0;
}

static int test_missing_inputs_give_idle_command(void)
{
    start_bout(AI_DIFFICULTY_HARD, 1, 100);
    PlayerCommand command = ai_think(NULL, &bout.arena, &bout.combat, 0, FIXED_DT);
    TEST_ASSERT_TRUE(!command.left_pressed && !command.right_pressed && !command.thrust_pressed);
    command = ai_think(&bout.ai, &bout.arena, &bout.combat, MAX_PLAYERS, FIXED_DT);
    TEST_ASSERT_TRUE(!command.left_pressed && !command.right_pressed && !command.thrust_pressed);
    return 0;
}

static int test_levels_get_sharper(void)
{
    for (i32 level = AI_DIFFICULTY_MEDIUM; level < AI_DIFFICULTY_COUNT; level++)
    {
        const AIProfile *weaker = ai_profile_for((AIDifficulty)(level - 1));
        const AIProfile *stronger = ai_profile_for((AIDifficulty)level);
        TEST_ASSERT_TRUE(stronger->reaction_time < weaker->reaction_time);
        TEST_ASSERT_TRUE(stronger->mistake_rate < weaker->mistake_rate);
        TEST_ASSERT_TRUE(stronger->range_error < weaker->range_error);
        TEST_ASSERT_TRUE(stronger->counter_rate > weaker->counter_rate);
    }
    return 0;
}

static i32 ticks_to_notice_guard(AIDifficulty difficulty)
{
    start_bout(difficulty, 1, 200);
    for (i32 tick = 0; tick < TICKS_PER_SECOND; tick++)
        ai_observe(&bout.ai, &bout.arena, &bout.combat, 0);
    bout.combat.fighters[1].state.sword_line = SWORD_LINE_HIGH;
    for (i32 tick = 1; tick <= TICKS_PER_SECOND; tick++)
    {
        ai_observe(&bout.ai, &bout.arena, &bout.combat, 0);
        AIContext ctx = ai_build_context(&bout.ai, &bout.arena, &bout.combat, 0, FIXED_DT);
        if (ctx.enemy.state.sword_line == SWORD_LINE_HIGH)
            return tick;
    }
    return 0;
}

static int test_guard_change_is_seen_after_reaction_time(void)
{
    for (i32 level = 0; level < AI_DIFFICULTY_COUNT; level++)
    {
        f32 expected = ai_profile_for((AIDifficulty)level)->reaction_time * TICKS_PER_SECOND;
        f32 noticed = (f32)ticks_to_notice_guard((AIDifficulty)level);
        TEST_ASSERT_TRUE(noticed >= expected - 1.0f && noticed <= expected + 2.0f);
    }
    return 0;
}

static int test_same_seed_repeats_commands(void)
{
    static PlayerCommand recorded[2 * TICKS_PER_SECOND];
    const PlayerCommand idle = {0};
    for (i32 run = 0; run < 2; run++)
    {
        start_bout(AI_DIFFICULTY_HARD, 42, 180);
        for (i32 tick = 0; tick < 2 * TICKS_PER_SECOND; tick++)
        {
            PlayerCommand command = step_bout(&idle);
            TEST_ASSERT_TRUE(!(command.left_pressed && command.right_pressed));
            if (run == 0)
                recorded[tick] = command;
            TEST_ASSERT_TRUE(memcmp(&recorded[tick], &command, sizeof(command)) == 0);
        }
    }
    return 0;
}

static int test_fallen_enemy_is_finished(void)
{
    const PlayerCommand idle = {0};
    start_bout(AI_DIFFICULTY_MEDIUM, 3, 120);
    for (i32 tick = 0; tick < 3 * TICKS_PER_SECOND && bout.combat.fighters[1].state.alive; tick++)
    {
        bout.combat.fighters[1].state.knocked_down = true;
        bout.combat.fighters[1].state.is_stunned = true;
        bout.combat.fighters[1].state.stun_timer = 1.0f;
        step_bout(&idle);
    }
    TEST_ASSERT_TRUE(!bout.combat.fighters[1].state.alive);
    TEST_ASSERT_TRUE(bout.combat.fighters[0].state.alive);
    return 0;
}

static int test_lost_sword_is_recovered(void)
{
    const PlayerCommand idle = {0};
    start_bout(AI_DIFFICULTY_EASY, 5, 400);
    bout.combat.fighters[0].state.has_sword = false;
    bout.combat.fighters[1].state.alive = false;
    bout.combat.ground_swords[0] =
        (GroundSword){.active = true, .pos = {CENTER_X - 150.0f, FLOOR_Y}};
    for (i32 tick = 0; tick < 2 * TICKS_PER_SECOND; tick++)
        step_bout(&idle);
    TEST_ASSERT_TRUE(bout.combat.fighters[0].state.has_sword);
    return 0;
}

static i32 survived_throws(AIDifficulty difficulty)
{
    const PlayerCommand idle = {0};
    i32 survived = 0;
    for (u32 seed = 0; seed < THROW_TRIALS; seed++)
    {
        start_bout(difficulty, seed, 330);
        bout.combat.fighters[1].state.sword_line = SWORD_LINE_LOW;
        PlayerCommand throwing = {.throw_pressed = true, .up_held = true};
        for (i32 tick = 0; tick < TICKS_PER_SECOND; tick++)
            step_bout(tick == 0 ? &throwing : &idle);
        survived += bout.combat.fighters[0].state.alive;
    }
    return survived;
}

static int test_experts_evade_more_throws(void)
{
    i32 easy = survived_throws(AI_DIFFICULTY_EASY);
    i32 expert = survived_throws(AI_DIFFICULTY_EXPERT);
    TEST_ASSERT_TRUE(expert > easy);
    TEST_ASSERT_TRUE(expert * 10 >= THROW_TRIALS * 8);
    return 0;
}

static int test_runner_heads_for_exit(void)
{
    const PlayerCommand idle = {0};
    start_bout(AI_DIFFICULTY_MEDIUM, 7, -300);
    bout.combat.runner_index = 0;
    f32 start = bout.combat.fighters[0].state.pos.x;
    for (i32 tick = 0; tick < TICKS_PER_SECOND; tick++)
        step_bout(&idle);
    TEST_ASSERT_TRUE(bout.combat.fighters[0].state.pos.x > start + 0.8f * PLAYER_MOVE_SPEED);
    return 0;
}

int run_ai_tests(void)
{
    TestCase cases[] = {
        {"defaults", test_defaults},
        {"missing_inputs_give_idle_command", test_missing_inputs_give_idle_command},
        {"levels_get_sharper", test_levels_get_sharper},
        {"guard_change_is_seen_after_reaction_time", test_guard_change_is_seen_after_reaction_time},
        {"same_seed_repeats_commands", test_same_seed_repeats_commands},
        {"fallen_enemy_is_finished", test_fallen_enemy_is_finished},
        {"lost_sword_is_recovered", test_lost_sword_is_recovered},
        {"experts_evade_more_throws", test_experts_evade_more_throws},
        {"runner_heads_for_exit", test_runner_heads_for_exit},
    };

    return run_test_cases("ai", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
