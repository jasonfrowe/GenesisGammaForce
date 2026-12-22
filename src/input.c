#include "input.h"

u16 in_held;
u16 in_pressed;

void input_init(void)
{
    JOY_setSupport(PORT_1, JOY_SUPPORT_6BTN);
    in_held = in_pressed = 0;
}

void input_update(void)
{
    u16 pad = JOY_readJoypad(JOY_1);
    u16 held = 0;
    if (pad & BUTTON_UP)
        held |= IN_UP;
    if (pad & BUTTON_DOWN)
        held |= IN_DOWN;
    if (pad & BUTTON_LEFT)
        held |= IN_LEFT;
    if (pad & BUTTON_RIGHT)
        held |= IN_RIGHT;
    if (pad & BUTTON_A)
        held |= IN_A;
    if (pad & BUTTON_B)
        held |= IN_B;
    if (pad & BUTTON_C)
        held |= IN_C;
    if (pad & (BUTTON_X | BUTTON_Z)) /* either side of the hyper: whichever the thumb is near */
        held |= IN_SWORD;
    if (pad & BUTTON_Y)
        held |= IN_HYPER;
    if (pad & BUTTON_START)
        held |= IN_START;
    /* A 3-button pad has no X, Y or Z: all three guns are the sword. */
    if (JOY_getJoypadType(JOY_1) != JOY_TYPE_PAD6 && (held & IN_GUNS) == IN_GUNS)
        held = (u16)((held & ~IN_GUNS) | IN_SWORD | IN_HYPER);
    in_pressed = (u16)(held & ~in_held);
    in_held = held;
}
