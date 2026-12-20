#ifndef VRAM_H
#define VRAM_H
#include <genesis.h>
#include "gen/gfx.h"

/*
 * VRAM tile layout (tile indices; SGDK's planes are 64x32 and sit above).
 *
 *   VT_FONT     HUD font, FONT_SETS colour sets of FONT_SET_GLYPHS
 *   VT_GROUND   the stage's ground tiles (plane B), 4 cells a 16x16 tile
 *   VT_SKY      the stage's sky layer or the boss's hull (plane A)
 *   VT_SPR      sprite art
 */
#define FONT_SET_GLYPHS 69 /* ASCII 32-95, then the FONT_CP glyphs */
#define FONT_SETS 6
#define VT_FONT TILE_USER_INDEX
#define VT_GROUND (VT_FONT + FONT_SETS * FONT_SET_GLYPHS)
#define VT_GROUND_N 256
#define VT_SKY (VT_GROUND + VT_GROUND_N)
#define VT_SKY_N 320 /* stage 8's sky: 72 tiles */
#define VT_SPR (VT_SKY + VT_SKY_N)
#define VT_SPR_PLAYER VT_SPR
#define VT_SPR_FLAME (VT_SPR_PLAYER + SPR_PLAYER_TILES)
#define VT_SPR_END (VT_SPR_FLAME + SPR_FLAME_TILES)

/* Palettes. */
#define PAL_FIRE PAL0
#define PAL_ENEMY PAL1
#define PAL_GROUND PAL2
#define PAL_SKY PAL3

#endif
