#ifndef HUD_H
#define HUD_H
#include <genesis.h>

/*
 * The HUD: the two side panels, plane B's columns 0-7 and 32-39 at high
 * priority, so they hide sprites leaving the playfield. Their columns keep
 * a vertical scroll of 0 while the ground scrolls between them (bg.c).
 *
 * Text colours are font sets loaded into VRAM, each a colour on the
 * panel's background (PAL0 entry 1).
 */
enum
{
    HC_WHITE,
    HC_GRAY,
    HC_CYAN,
    HC_YELLOW,
    HC_RED,
    HC_BORDER,
};

#define HUD_COLS 40
#define HUD_ROWS 28
#define HUD_PANEL_W 8
#define HUD_RIGHT 32 /* first column of the right panel */

/* CP437 glyphs, as MegaGammaForce's HUD writes them. */
#define GLYPH_VLINE2 0xBA
#define GLYPH_HLINE2 0xCD
#define GLYPH_BLOCK 0xDB
#define GLYPH_HALF 0xDD
#define GLYPH_DOT 0xFA

void hud_init(void);
/* Both panels empty, with their inner borders. */
void hud_frame(void);
void hud_text(u8 col, u8 row, const char *s, u8 color);
void hud_fill(u8 col, u8 row, u8 n, u8 glyph, u8 color);
void hud_u16(u8 col, u8 row, u16 v, u8 width, u8 color);

#endif
