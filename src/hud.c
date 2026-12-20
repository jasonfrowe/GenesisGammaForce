#include "hud.h"
#include "gen/gfx.h"
#include "vram.h"

/* Each set's text colour, a PAL0 (FIRE) entry; the background is entry 1. */
static const u8 set_fg[FONT_SETS] = {
    [HC_WHITE] = 8, [HC_GRAY] = 4, [HC_CYAN] = 7, [HC_YELLOW] = 12, [HC_RED] = 13, [HC_BORDER] = 2,
};
#define FONT_BG 1

static void load_set(u8 set)
{
    static u32 tiles[FONT_SET_GLYPHS * 8];
    u32 fg = set_fg[set], *t = tiles;
    for (u16 i = 0; i < FONT_SET_GLYPHS; i++) {
        /* ASCII 32-95, then the glyphs after the font's 96. */
        u16 g = i < 64 ? i : (u16)(96 + i - 64);
        const u8 *rows = &font_bits[g * 8];
        for (u8 y = 0; y < 8; y++) {
            u32 v = 0;
            u8 bits = rows[y];
            for (u8 x = 0; x < 8; x++)
                v = (v << 4) | ((bits & (0x80 >> x)) ? fg : FONT_BG);
            *t++ = v;
        }
    }
    VDP_loadTileData(tiles, VT_FONT + set * FONT_SET_GLYPHS, FONT_SET_GLYPHS, CPU);
}

static u16 glyph_index(u8 c)
{
    if (c >= 'a' && c <= 'z')
        c = (u8)(c - 32);
    if (c >= 32 && c < 96)
        return (u16)(c - 32);
    switch (c) {
    case GLYPH_VLINE2: return 64 + FONT_CPBA - 96;
    case GLYPH_HLINE2: return 64 + FONT_CPCD - 96;
    case GLYPH_BLOCK: return 64 + FONT_CPDB - 96;
    case GLYPH_HALF: return 64 + FONT_CPDD - 96;
    case GLYPH_DOT: return 64 + FONT_CPFA - 96;
    }
    return 0; /* a space */
}

static inline u16 cell(u8 glyph, u8 color)
{
    return TILE_ATTR_FULL(PAL0, TRUE, FALSE, FALSE, VT_FONT + color * FONT_SET_GLYPHS + glyph_index(glyph));
}

void hud_init(void)
{
    for (u8 s = 0; s < FONT_SETS; s++)
        load_set(s);
    hud_frame();
}

void hud_frame(void)
{
    VDP_fillTileMapRect(BG_B, cell(' ', HC_WHITE), 0, 0, HUD_PANEL_W, HUD_ROWS);
    VDP_fillTileMapRect(BG_B, cell(' ', HC_WHITE), HUD_RIGHT, 0, HUD_COLS - HUD_RIGHT, HUD_ROWS);
    VDP_fillTileMapRect(BG_B, cell(GLYPH_VLINE2, HC_BORDER), HUD_PANEL_W - 1, 0, 1, HUD_ROWS);
    VDP_fillTileMapRect(BG_B, cell(GLYPH_VLINE2, HC_BORDER), HUD_RIGHT, 0, 1, HUD_ROWS);
}

void hud_text(u8 col, u8 row, const char *s, u8 color)
{
    u16 buf[HUD_COLS];
    u8 n = 0;
    while (*s && col + n < HUD_COLS)
        buf[n++] = cell((u8)*s++, color);
    VDP_setTileMapDataRow(BG_B, buf, row, col, n, CPU);
}

void hud_fill(u8 col, u8 row, u8 n, u8 glyph, u8 color)
{
    VDP_fillTileMapRect(BG_B, cell(glyph, color), col, row, n, 1);
}

void hud_u16(u8 col, u8 row, u16 v, u8 width, u8 color)
{
    char buf[6];
    u8 i = 5;
    buf[5] = 0;
    do {
        buf[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i);
    while (i > 5 - width)
        buf[--i] = ' ';
    hud_text(col, row, buf + i, color);
}
