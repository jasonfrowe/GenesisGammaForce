#ifndef PFTEXT_H
#define PFTEXT_H
#include <genesis.h>

/*
 * Text over the playfield: MGF wrote it into its text layer with a
 * transparent background; here a row of 24 cells is drawn into its own
 * tiles (from font_bits, with a dark drop shadow) and shown as up to six
 * 32x8 sprites, one per four cells that have something in them.
 *
 * A row needs one of the VT_TEXT slots while it has text; the title, which
 * shows more rows than that, also takes the overlay's (pft_overlay).
 * Columns here are 0-23 across the playfield; colours are HUD HC_ ones.
 */
void pft_init(void);
void pft_clear_all(void);
void pft_text(u8 col, u8 row, const char *s, u8 color);
void pft_fill(u8 col, u8 row, u8 n, u8 glyph, u8 color); /* glyph: font_bits index */
void pft_clear_row(u8 row);
/* Let rows use the overlay's VRAM too (only while nothing else does). */
void pft_overlay(bool on);
/* Draw rows that changed (a few a frame) and add the sprites. */
void pft_draw(void);

extern volatile u8 pft_missing; /* rows with text that had no slot, last frame */

#endif
