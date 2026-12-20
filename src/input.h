#ifndef INPUT_H
#define INPUT_H
#include <genesis.h>

/*
 * Controls (docs/PLAN.md). A, B and C are the three guns; holding two of
 * them fires their combination, as in MegaGammaForce.
 *
 *   d-pad  move          A  Vulcan     B  Homing     C  Spread
 *   A+B    Homing Plasma A+C Wide Shot B+C Homing Missile
 *   X      Radiant Sword Y  Hyper Sword Start  start / pause
 *
 * On a 3-button pad A+B+C is the sword, and the Hyper Sword once the gauge
 * is full (both bits are set; the player takes the hyper only when full).
 */
#define IN_UP 0x0001
#define IN_DOWN 0x0002
#define IN_LEFT 0x0004
#define IN_RIGHT 0x0008
#define IN_A 0x0010
#define IN_B 0x0020
#define IN_C 0x0040
#define IN_START 0x0080
#define IN_SWORD 0x0100
#define IN_HYPER 0x0200
#define IN_GUNS (IN_A | IN_B | IN_C)
#define IN_FIRE (IN_GUNS | IN_SWORD | IN_HYPER)

extern u16 in_held;
extern u16 in_pressed; /* went down this frame */

void input_init(void);
void input_update(void);

#endif
