#ifndef HUD_H
#define HUD_H
#include <genesis.h>

/*
 * The HUD, with MGF's interface (hud.h there). MGF drew it as a text layer
 * over everything; here it is in two parts:
 *
 * - The side panels: plane B's columns 0-7 and 32-39 at high priority, so
 *   they hide sprites leaving the playfield. Their columns keep a vertical
 *   scroll of 0 while the ground scrolls between them (bg.c). A glyph is a
 *   tile per colour, made only for the colours that show it (import_mgf.py).
 *   MGF's HUD sprites (score digits, icons, gems, portrait) are panel tiles
 *   too: hud_gfx().
 * - Text over the playfield (columns 8-31): sprites, drawn by pftext.c.
 *
 * hud_text() and the rest pick by column, so MGF's calls work unchanged.
 */

/* HUD palette (MGF's palettes.HUD), mapped to PAL0 entries (gen hud_color). */
enum
{
    HC_CLEAR = 0,
    HC_PANEL = 1,
    HC_BORDER = 2,
    HC_WHITE = 3,
    HC_GRAY = 4,
    HC_CYAN = 5,
    HC_YELLOW = 6,
    HC_RED = 7,
    HC_BLUE = 8,
    HC_GREEN = 9,
    HC_ORANGE = 10,
    HC_PINK = 11,
    HC_DIM = 12,
    HC_DARK = 13,
    HC_VIOLET = 14,
    HC_BLACK = 15,
};

#define HUD_COLS 40
#define HUD_ROWS 28 /* MGF's 30, less the 16 lines the Genesis lacks */
#define HUD_LEFT 0
#define HUD_RIGHT 32
#define HUD_PANEL_W 8
#define HUD_PF_COL 8 /* first column over the playfield */

/* CP437 glyphs, as MGF's HUD writes them. */
#define GLYPH_VLINE2 0xBA
#define GLYPH_HLINE2 0xCD
#define GLYPH_BLOCK 0xDB
#define GLYPH_HALF 0xDD
#define GLYPH_DOT 0xFA

void hud_init(void);
/* Draw both panels empty and clear the playfield text. */
void hud_frame(void);
void hud_text(u8 col, u8 row, const char *s, u8 fg, u8 bg);
/* Text centered in the playfield, transparent background. */
void hud_center(u8 row, const char *s, u8 fg);
void hud_clear_row(u8 row);
void hud_fill(u8 col, u8 row, u8 n, u8 glyph, u8 fg, u8 bg);
void hud_digits(u8 col, u8 row, const u8 *digits, u8 n, u8 fg);
void hud_u16(u8 col, u8 row, u16 v, u8 width, u8 fg, u8 bg);
void hud_bar(u8 col, u8 row, u8 width, u8 filled_eighths_total, u8 fg);

/* A w x h cell graphic on a panel, its tiles column first from vt. */
void hud_gfx(u8 col, u8 row, u16 vt, u8 w, u8 h, u8 pal);
/* Blank panel cells. */
void hud_blank(u8 col, u8 row, u8 w, u8 h);

#endif
