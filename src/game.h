#ifndef GAME_H
#define GAME_H
#include <genesis.h>

/*
 * Coordinates, as MegaGammaForce's (src/game.h there):
 *
 * Game space: the playfield, PF_W x PF_H pixels, origin top left, drawn at
 * screen x PF_X between the two HUD panels. The Genesis shows 224 lines,
 * so the playfield is 16 lines shorter than the Picocomputer's 240.
 *
 * Players and enemies use 12.4 fixed point in game space (Q4).
 */
#define SCREEN_W 320
#define SCREEN_H 224
#define PF_X 64
#define PF_W 192
#define PF_H 224
#define Q4(px) ((s16)((px) * 16))

extern u16 frame_count;        /* increments every game frame */
extern volatile u16 lag_frames; /* frames the game logic overran */

#endif
