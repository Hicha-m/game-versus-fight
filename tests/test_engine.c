#include "engine/engine_internal.h"
#include "test_common.h"

#include <SDL3/SDL.h>

static Engine *try_init_engine(void)
{
    EngineConfig config = {
        .title = "test",
        .window_width = 320,
        .window_height = 240,
    };

    SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    return engine_create(&config);
}

static int test_engine_init_creates_renderer(void)
{
    Engine *engine = try_init_engine();
    TEST_ASSERT_TRUE(engine != NULL);

    TEST_ASSERT_TRUE(engine_is_running(engine));
    TEST_ASSERT_TRUE(engine_get_window_handle(engine) != NULL);
    TEST_ASSERT_TRUE(engine_get_renderer_handle(engine) != NULL);
    engine_destroy(engine);
    return 0;
}

static int test_engine_shutdown_stops_running(void)
{
    Engine *engine = try_init_engine();
    TEST_ASSERT_TRUE(engine != NULL);

    engine_request_stop(engine);
    TEST_ASSERT_TRUE(!engine_is_running(engine));
    engine_destroy(engine);
    return 0;
}

static int test_engine_shutdown_is_idempotent(void)
{
    engine_destroy(NULL);
    return 0;
}

static int test_engine_init_rejects_invalid_arguments(void)
{
    TEST_ASSERT_TRUE(engine_create(NULL) == NULL);
    return 0;
}

static void push_key(SDL_EventType type, SDL_Scancode scancode)
{
    SDL_Event event = {.key = {.type = type, .scancode = scancode}};
    SDL_PushEvent(&event);
}

static int test_tap_shorter_than_a_frame_is_seen(void)
{
    Engine *engine = try_init_engine();
    u16 keys[ACTION_COUNT] = {[ACTION_JUMP] = KEY_CODE_SPACE};
    FrameInput input;
    TEST_ASSERT_TRUE(engine != NULL);
    engine_set_keys(engine, 0, keys);
    push_key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE);
    push_key(SDL_EVENT_KEY_UP, SDL_SCANCODE_SPACE);
    engine_poll_input(engine, &input);
    bool seen = input.players[0].actions[ACTION_JUMP].pressed;
    engine_poll_input(engine, &input);
    bool repeated = input.players[0].actions[ACTION_JUMP].pressed;
    engine_destroy(engine);
    TEST_ASSERT_TRUE(seen);
    TEST_ASSERT_TRUE(!repeated);
    return 0;
}

static int test_rebinding_a_held_key_does_not_press_it_again(void)
{
    Engine engine = {0};
    bool keyboard[KEY_CODE_LIMIT] = {[KEY_CODE_J] = true};
    u16 keys[ACTION_COUNT] = {[ACTION_THRUST] = KEY_CODE_J};
    FrameInput input = {0};
    engine_sample_keyboard(&engine, keyboard, &input);
    engine_set_keys(&engine, 0, keys);
    engine_sample_keyboard(&engine, keyboard, &input);
    TEST_ASSERT_TRUE(input.players[0].actions[ACTION_THRUST].down);
    TEST_ASSERT_TRUE(!input.players[0].actions[ACTION_THRUST].pressed);
    return 0;
}

static int test_tap_released_before_the_tick_stays_down_for_it(void)
{
    FrameInput accumulated = {0}, sampled = {0};
    sampled.players[0].actions[ACTION_RIGHT] = (InputState){.down = true, .pressed = true};
    input_accumulate_frame(&accumulated, &sampled);
    sampled.players[0].actions[ACTION_RIGHT] = (InputState){.released = true};
    input_accumulate_frame(&accumulated, &sampled);
    TEST_ASSERT_TRUE(accumulated.players[0].actions[ACTION_RIGHT].down);
    input_clear_edges(&accumulated);
    input_accumulate_frame(&accumulated, &sampled);
    TEST_ASSERT_TRUE(!accumulated.players[0].actions[ACTION_RIGHT].down);
    return 0;
}

int run_engine_tests(void)
{
    TestCase cases[] = {
        {"init_creates_renderer", test_engine_init_creates_renderer},
        {"shutdown_stops_running", test_engine_shutdown_stops_running},
        {"shutdown_is_idempotent", test_engine_shutdown_is_idempotent},
        {"init_rejects_invalid_arguments", test_engine_init_rejects_invalid_arguments},
        {"tap_shorter_than_a_frame_is_seen", test_tap_shorter_than_a_frame_is_seen},
        {"rebinding_a_held_key_does_not_press_it_again",
         test_rebinding_a_held_key_does_not_press_it_again},
        {"tap_released_before_the_tick_stays_down_for_it",
         test_tap_released_before_the_tick_stays_down_for_it},
    };

    return run_test_cases("engine", cases, (int)(sizeof(cases) / sizeof(cases[0])));
}
