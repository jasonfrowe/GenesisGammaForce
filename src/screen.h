#ifndef SCREEN_TEXT_H
#define SCREEN_TEXT_H
#include <genesis.h>
#include "vram.h"

/*
 * Screens that aren't the game's: the cutscenes, the high scores, the
 * jukebox. All on plane A, black behind, the text on PAL0 (which stays).
 * The stage's tiles are overwritten: stage_load() must come before the
 * game's screen does.
 */
#define SCR_GLYPHS 64 /* ASCII 32-95 */
#define VT_WHITE VT_STAGE
#define VT_AMBER (VT_WHITE + SCR_GLYPHS)
#define VT_STRIPE (VT_AMBER + SCR_GLYPHS)
#define VT_SCREEN (VT_STRIPE + 1) /* free from here to VT_STAGE_END; so is the overlay */

typedef enum
{
    INK_WHITE,
    INK_AMBER,
} ink_t;

/* The display off, both planes cleared, the font loaded. */
void scr_open(void);
/* The display back on. */
void scr_show(void);
void scr_char(u8 col, u8 row, char c, ink_t ink);
void scr_text(u8 col, u8 row, const char *s, ink_t ink);
/* Centred, over whatever the row had. */
void scr_center(u8 row, const char *s, ink_t ink);
void scr_clear(u8 row, u8 n);
void scr_stripe(u8 row);
/* Letters twice the size, their tiles (4 each) from vt, on pal. Returns the
 * next tile. */
u16 scr_big(u8 col, u8 row, const char *s, ink_t ink, u16 pal, u16 vt);

#endif
