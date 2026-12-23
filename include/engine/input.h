#ifndef INPUT_H
#define INPUT_H

#include "core/types.h"
#include "core/constants.h"

#define KEY_CODE_LIMIT 512

typedef enum KeyCode
{
    KEY_CODE_A = 4,
    KEY_CODE_D = 7,
    KEY_CODE_J = 13,
    KEY_CODE_K = 14,
    KEY_CODE_S = 22,
    KEY_CODE_W = 26,
    KEY_CODE_DIGIT_1 = 30,
    KEY_CODE_DIGIT_0 = 39,
    KEY_CODE_RETURN = 40,
    KEY_CODE_ESCAPE = 41,
    KEY_CODE_BACKSPACE = 42,
    KEY_CODE_SPACE = 44,
    KEY_CODE_F3 = 60,
    KEY_CODE_F11 = 68,
    KEY_CODE_ARROW_RIGHT = 79,
    KEY_CODE_ARROW_LEFT = 80,
    KEY_CODE_ARROW_DOWN = 81,
    KEY_CODE_ARROW_UP = 82,
    KEY_CODE_RIGHT_CTRL = 228,
    KEY_CODE_RIGHT_SHIFT = 229
} KeyCode;

typedef struct InputState
{
    bool down;
    bool pressed;
    bool released;
} InputState;

typedef enum
{
    ACTION_RIGHT,
    ACTION_LEFT,
    ACTION_UP,
    ACTION_DOWN,
    ACTION_JUMP,
    ACTION_THRUST,
    ACTION_THROW,
    ACTION_COUNT
} ACTION;

typedef struct
{
    InputState actions[ACTION_COUNT];
} PlayerInput;

typedef struct FrameInput
{
    PlayerInput players[MAX_PLAYERS];
    InputState pause;
    bool quit_requested;
    u16 key_pressed;
} FrameInput;

void input_reset_frame(FrameInput *input);
void input_clear_edges(FrameInput *input);
void input_accumulate_frame(FrameInput *accumulated, const FrameInput *sampled);

#endif
