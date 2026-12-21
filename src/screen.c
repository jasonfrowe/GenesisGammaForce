// Full screens of text (cutscene.c, hiscore.c, jukebox.c).
#include "screen.h"
#include "bg.h"
#include "game.h"
#include "gen/gfx.h"

/* Entries (PAL0's) for a glyph's rows, top to bottom: lit from above. */
static const u8 inks[2][8] = {
    [INK_WHITE] = {8, 8, 8, 8, 5, 5, 4, 4},
    [INK_AMBER] = {12, 12, 12, 12, 11, 11, 11, 11},
};

static u32 glyph_row(u8 bits, u8 ink)
{
    u32 v = 0;
    for (u8 x = 0; x < 8; x++)
        v = (v << 4) | ((bits & (0x80 >> x)) ? ink : 0);
    return v;
}

static void load_font(void)
{
    u32 t[8];
    for (u8 g = 0; g < SCR_GLYPHS; g++) {
        for (u8 y = 0; y < 8; y++)
            t[y] = glyph_row(font_bits[g * 8 + y], inks[INK_WHITE][y]);
        VDP_loadTileData(t, (u16)(VT_WHITE + g), 1, CPU);
        for (u8 y = 0; y < 8; y++)
            t[y] = glyph_row(font_bits[g * 8 + y], inks[INK_AMBER][y]);
        VDP_loadTileData(t, (u16)(VT_AMBER + g), 1, CPU);
    }
    /* Hazard stripes, amber and black. */
    for (u8 y = 0; y < 8; y++) {
        u32 v = 0;
        for (u8 x = 0; x < 8; x++)
            v = (v << 4) | (y == 0 || y == 7 ? 0 : ((x + y) & 4) ? 12 : 1);
        t[y] = v;
    }
    VDP_loadTileData(t, VT_STRIPE, 1, CPU);
}

void scr_open(void)
{
    VDP_setEnable(FALSE);
    bg_screen_clear();
    VDP_setBackgroundColor(0);
    load_font();
}

void scr_show(void)
{
    VDP_setEnable(TRUE);
    frame_loaded = TRUE;
}

void scr_char(u8 col, u8 row, char c, ink_t ink)
{
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE,
                                          (ink == INK_AMBER ? VT_AMBER : VT_WHITE) + (u8)(c - 32)), col, row);
}

void scr_text(u8 col, u8 row, const char *s, ink_t ink)
{
    while (*s)
        scr_char(col++, row, *s++, ink);
}

void scr_center(u8 row, const char *s, ink_t ink)
{
    scr_clear(row, 1);
    scr_text((u8)((40 - strlen(s)) >> 1), row, s, ink);
}

void scr_clear(u8 row, u8 n)
{
    VDP_clearTileMapRect(BG_A, 0, row, 40, n);
}

void scr_stripe(u8 row)
{
    VDP_fillTileMapRect(BG_A, TILE_ATTR_FULL(PAL_FIRE, FALSE, FALSE, FALSE, VT_STRIPE), 0, row, 40, 1);
}

u16 scr_big(u8 c, u8 r, const char *s, ink_t ink, u16 pal, u16 vt)
{
    for (; *s; s++, c += 2) {
        const u8 *bits = &font_bits[(u8)(*s - 32) * 8];
        u32 t[4][8]; /* TL BL TR BR */
        for (u8 y = 0; y < 16; y++) {
            u8 b = bits[y >> 1];
            u16 w = 0;
            for (u8 x = 0; x < 8; x++)
                if (b & (0x80 >> x))
                    w |= (u16)(0xC000 >> (x * 2));
            t[y >> 3][y & 7] = glyph_row((u8)(w >> 8), inks[ink][y >> 1]);
            t[2 + (y >> 3)][y & 7] = glyph_row((u8)w, inks[ink][y >> 1]);
        }
        VDP_loadTileData(t[0], vt, 4, CPU);
        VDP_fillTileMapRectInc(BG_A, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, vt), c, r, 1, 2);
        VDP_fillTileMapRectInc(BG_A, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, vt + 2), (u16)(c + 1), r, 1, 2);
        vt += 4;
    }
    return vt;
}
