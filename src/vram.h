#ifndef VRAM_H
#define VRAM_H
#include <genesis.h>
#include "gen/gfx.h"

/*
 * VRAM, as tile indices. gtools/import_mgf.py lays it out (gen/gfx.h has
 * the numbers) and prints the budget; SGDK's 64x32 planes sit above.
 *
 *   VT_FONT     the side panels' glyphs (only those each colour needs)
 *   VT_<SHEET>  resident sprites and HUD graphics; the small ones fill the
 *               window plane's unused 4 KB and the top of VRAM
 *   VT_OVERLAY  shared, one user at a time (overlay.c): the hyper sword
 *               and its beam, a banner, or more playfield text rows
 *   VT_TEXT     playfield text rows (pftext.c)
 *   VT_STAGE    loaded with the stage, in this order: ground, sky (bg.c),
 *     ..END     its enemies' art (enemies.c); at the boss, the boss's art
 *               over the sky (boss.c); on the title, the logo after the ground
 */

/* Palettes. */
#define PAL_FIRE PAL0
#define PAL_ENEMY PAL1
#define PAL_GROUND PAL2
#define PAL_SKY PAL3
#define PAL_BOSS PAL3

#endif
