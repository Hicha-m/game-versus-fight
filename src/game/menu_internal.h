#ifndef MENU_INTERNAL_H
#define MENU_INTERNAL_H

#include "ui/menu.h"

typedef enum MenuBackInput
{
    BACK_ON_THROW = 1 << 0,
    BACK_ON_LEFT = 1 << 1,
    BACK_ON_PAUSE = 1 << 2
} MenuBackInput;

typedef struct MenuScreen
{
    i32 option_count;
    u32 back_inputs;
    MenuState back_state;
    void (*back)(MenuContext *menu);
    bool (*capture_input)(MenuContext *menu, const FrameInput *input);
    void (*adjust)(MenuContext *menu, const FrameInput *input);
    void (*confirm)(MenuContext *menu);
} MenuScreen;

const MenuScreen *menu_screen(MenuState state);
u32 menu_random_seed(MenuContext *menu);

#endif
