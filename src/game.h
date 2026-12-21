#ifndef GAME_H
#define GAME_H
#include <genesis.h>
#include "art.h" /* ET_ enemy types, COL_ chain colours */

/*
 * Coordinates, as MegaGammaForce's (src/game.h there):
 *
 * Game space: the playfield, PF_W x PF_H pixels, origin top left, drawn at
 * screen x PF_X between the two HUD panels. The Genesis shows 224 lines,
 * so the playfield is 16 lines shorter than the Picocomputer's 240.
 *
 * Bullet space: game space shifted so the visible playfield and a margin
 * fit in a byte: bx = gx + BS_X, by = gy + BS_Y. Bullets and shots keep
 * 8.8 fixed point positions in bullet space, so the high byte is the
 * pixel, and leaving the byte range means leaving the screen.
 *
 * Players and enemies use 12.4 fixed point in game space (Q4).
 */
#define SCREEN_W 320
#define SCREEN_H 224
#define PF_X 64
#define PF_W 192
#define PF_H 224
#define BS_X 32
#define BS_Y 8
#define Q4(px) ((s16)((px) * 16))

extern u16 frame_count;         /* increments every game frame */
extern volatile u16 lag_frames; /* frames the game logic overran */
/* Set by a frame that loaded a stage behind the curtain, so its overrun is
 * not counted in lag_frames. */
extern bool frame_loaded;

/*
 * AtariGammaForce's difficulty modes, chosen on the title. EXPERT is MGF's
 * game as it is. NORMAL has about half the enemy bullets (bullets.c). TEDDY
 * BEAR has NORMAL's, five ships instead of three, and armour: each ship takes
 * a hit before it is lost, and is blue while it can (player.c).
 */
enum
{
    DIFF_EXPERT,
    DIFF_NORMAL,
    DIFF_TEDDY,
    DIFF_COUNT,
};
extern volatile u8 difficulty; /* poked by test scripts */

#endif
